#include "Arduino.h"
#include "TFT_eSPI.h"
#include <esp_adc_cal.h>
#include "pin_config.h"

// LCD init commands for newer display revision
#define LCD_MODULE_CMD_1

// ZE15-CO sensor packet structure (initiative upload mode, 9 bytes)
// Byte 0: 0xFF (start)
// Byte 1: 0x04 (gas type = CO)
// Byte 2: 0x03 (unit = ppm)
// Byte 3: 0x01 (number of decimal places)
// Byte 4: concentration high byte (bit 7 = sensor fault flag, low 5 bits = data)
// Byte 5: concentration low byte
// Byte 6: full range high byte
// Byte 7: full range low byte
// Byte 8: checksum
#define ZE15_PACKET_SIZE   9
#define ZE15_START_BYTE    0xFF
#define ZE15_GAS_CO        0x04

// CO thresholds for breathing air (EN 12021 standard: max 5 ppm)
#define CO_THRESHOLD_SAFE       5.0f   // ppm - safe for breathing air
#define CO_THRESHOLD_CAUTION    9.0f   // ppm - approaching limit
#define CO_THRESHOLD_DANGER     25.0f  // ppm - stop compressor immediately

// Display colors (RGB565)
#define COLOR_BG             TFT_BLACK
#define COLOR_SAFE           0x07E0  // Green
#define COLOR_CAUTION        0xFFE0  // Yellow
#define COLOR_DANGER         0xFDA0  // Orange
#define COLOR_CRITICAL       0xF800  // Red
#define COLOR_HEADER         0x5AEB  // Dark grey-blue
#define COLOR_UNIT           0xBDF7  // Light grey
#define COLOR_NO_DATA        0x7BEF  // Mid grey

// Screen dimensions in landscape
#define SCREEN_W  320
#define SCREEN_H  170

TFT_eSPI tft = TFT_eSPI();
TFT_eSprite spr = TFT_eSprite(&tft);  // Sprite for flicker-free updates

#if defined(LCD_MODULE_CMD_1)
typedef struct {
    uint8_t cmd;
    uint8_t data[14];
    uint8_t len;
} lcd_cmd_t;

lcd_cmd_t lcd_st7789v[] = {
    {0x11, {0}, 0 | 0x80},
    {0x3A, {0X05}, 1},
    {0xB2, {0X0B, 0X0B, 0X00, 0X33, 0X33}, 5},
    {0xB7, {0X75}, 1},
    {0xBB, {0X28}, 1},
    {0xC0, {0X2C}, 1},
    {0xC2, {0X01}, 1},
    {0xC3, {0X1F}, 1},
    {0xC6, {0X13}, 1},
    {0xD0, {0XA7}, 1},
    {0xD0, {0XA4, 0XA1}, 2},
    {0xD6, {0XA1}, 1},
    {0xE0, {0XF0, 0X05, 0X0A, 0X06, 0X06, 0X03, 0X2B, 0X32, 0X43, 0X36, 0X11, 0X10, 0X2B, 0X32}, 14},
    {0xE1, {0XF0, 0X08, 0X0C, 0X0B, 0X09, 0X24, 0X2B, 0X22, 0X43, 0X38, 0X15, 0X16, 0X2F, 0X37}, 14},
};
#endif

// Battery voltage range (LiPo single cell)
#define BAT_VOLTAGE_FULL     4200    // mV - fully charged
#define BAT_VOLTAGE_EMPTY    3300    // mV - considered empty
#define BAT_NO_BATTERY       4300    // mV - above this = no battery (USB power only)

// State
float co_ppm = -1.0f;               // Current reading (-1 = no data)
float co_ppm_peak = 0.0f;           // Peak value since boot
unsigned long lastReadingMs = 0;     // Timestamp of last valid reading
unsigned long lastDisplayMs = 0;     // Timestamp of last display update
bool sensorTimeout = false;          // True if no data for >5 seconds
bool sensorFault = false;            // True if sensor reports fault (high bit of byte 4)
uint8_t rxBuf[ZE15_PACKET_SIZE];     // Receive buffer
uint8_t rxIndex = 0;                 // Current position in buffer
uint32_t batteryMv = 0;             // Battery voltage in mV
int batteryPercent = -1;             // Battery percentage (-1 = no battery)

// Returns the status color based on CO level
uint16_t getStatusColor(float ppm) {
    if (ppm < 0)                     return COLOR_NO_DATA;
    if (ppm <= CO_THRESHOLD_SAFE)    return COLOR_SAFE;
    if (ppm <= CO_THRESHOLD_CAUTION) return COLOR_CAUTION;
    if (ppm <= CO_THRESHOLD_DANGER)  return COLOR_DANGER;
    return COLOR_CRITICAL;
}

// Returns the status label based on CO level
const char* getStatusLabel(float ppm) {
    if (ppm < 0)                     return "NO SENSOR";
    if (ppm <= CO_THRESHOLD_SAFE)    return "SAFE";
    if (ppm <= CO_THRESHOLD_CAUTION) return "CAUTION";
    if (ppm <= CO_THRESHOLD_DANGER)  return "DANGER";
    return "CRITICAL";
}

// Validate ZE07-CO checksum: invert of (sum of bytes 1..7) + 1
bool validateChecksum(const uint8_t* buf) {
    uint8_t sum = 0;
    for (int i = 1; i < 8; i++) {
        sum += buf[i];
    }
    uint8_t expected = (~sum) + 1;
    return buf[8] == expected;
}

// Read battery voltage via ADC
void readBattery() {
    esp_adc_cal_characteristics_t adc_chars;
    esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_11, ADC_WIDTH_BIT_12, 1100, &adc_chars);
    uint32_t raw = analogRead(PIN_BAT_VOLT);
    batteryMv = esp_adc_cal_raw_to_voltage(raw, &adc_chars) * 2;  // Voltage divider 1:2

    if (batteryMv > BAT_NO_BATTERY) {
        batteryPercent = -1;  // No battery, running on USB
    } else {
        batteryPercent = map(constrain(batteryMv, BAT_VOLTAGE_EMPTY, BAT_VOLTAGE_FULL),
                             BAT_VOLTAGE_EMPTY, BAT_VOLTAGE_FULL, 0, 100);
    }
}

// Draw battery icon in header (right side)
void drawBatteryIcon(int x, int y) {
    int w = 28, h = 12;

    // Battery outline
    spr.drawRect(x, y, w, h, TFT_WHITE);
    // Battery terminal nub
    spr.fillRect(x + w, y + 3, 2, h - 6, TFT_WHITE);

    if (batteryPercent < 0) {
        // No battery - show USB icon (simple "U" shape)
        spr.setTextColor(TFT_WHITE, COLOR_HEADER);
        spr.setTextDatum(MC_DATUM);
        spr.drawString("USB", x + w / 2, y + h / 2, 1);
    } else {
        // Fill level
        int fillW = (w - 4) * batteryPercent / 100;
        uint16_t fillColor;
        if (batteryPercent > 50)      fillColor = COLOR_SAFE;
        else if (batteryPercent > 20) fillColor = COLOR_CAUTION;
        else                          fillColor = COLOR_CRITICAL;

        spr.fillRect(x + 2, y + 2, fillW, h - 4, fillColor);

        // Percentage text next to icon
        spr.setTextColor(TFT_WHITE, COLOR_HEADER);
        spr.setTextDatum(TR_DATUM);
        spr.drawString(String(batteryPercent) + "%", x - 3, y, 1);
    }
}

// Parse incoming UART bytes from ZE15-CO (initiative upload mode)
void processSensorData() {
    while (Serial1.available()) {
        uint8_t b = Serial1.read();

        if (rxIndex == 0) {
            // Wait for start byte
            if (b == ZE15_START_BYTE) {
                rxBuf[0] = b;
                rxIndex = 1;
            }
            continue;
        }

        rxBuf[rxIndex++] = b;

        if (rxIndex >= ZE15_PACKET_SIZE) {
            rxIndex = 0;

            // Validate: must be CO gas type and correct checksum
            if (rxBuf[1] == ZE15_GAS_CO && validateChecksum(rxBuf)) {
                // Bit 7 of byte 4 is sensor fault flag (1 = fault, 0 = OK)
                sensorFault = (rxBuf[4] & 0x80) != 0;

                // Use only the low 5 bits of byte 4 for concentration
                int highByte = rxBuf[4] & 0x1F;
                int raw = (highByte << 8) | rxBuf[5];

                // ZE15-CO concentration = raw * 0.1 ppm
                co_ppm = raw * 0.1f;

                if (co_ppm > co_ppm_peak) {
                    co_ppm_peak = co_ppm;
                }

                lastReadingMs = millis();
                sensorTimeout = false;
            }
        }
    }
}

// Draw the full display using a sprite (flicker-free)
void updateDisplay() {
    uint16_t statusColor = getStatusColor(co_ppm);
    const char* statusLabel = getStatusLabel(co_ppm);

    spr.fillSprite(COLOR_BG);

    // --- Header bar ---
    spr.fillRect(0, 0, SCREEN_W, 28, COLOR_HEADER);
    spr.setTextColor(TFT_WHITE, COLOR_HEADER);
    spr.setTextDatum(TL_DATUM);
    spr.drawString("CO MONITOR", 8, 6, 2);

    // Battery icon in header (right side)
    drawBatteryIcon(SCREEN_W - 34, 8);

    // Sensor status indicator in header (left of battery)
    if (sensorTimeout || co_ppm < 0) {
        spr.fillCircle(SCREEN_W - 70, 14, 5, COLOR_CRITICAL);
    } else if (sensorFault) {
        spr.fillCircle(SCREEN_W - 70, 14, 5, COLOR_CAUTION);
    } else {
        spr.fillCircle(SCREEN_W - 70, 14, 5, COLOR_SAFE);
    }

    // --- Status banner ---
    spr.fillRect(0, 30, SCREEN_W, 30, statusColor);
    uint16_t bannerText = (statusColor == COLOR_CAUTION) ? TFT_BLACK : TFT_WHITE;
    spr.setTextColor(bannerText, statusColor);
    spr.setTextDatum(MC_DATUM);
    spr.drawString(statusLabel, SCREEN_W / 2, 45, 2);

    // --- Main CO reading ---
    spr.setTextDatum(MC_DATUM);
    if (co_ppm < 0) {
        spr.setTextColor(COLOR_NO_DATA, COLOR_BG);
        spr.drawString("---", SCREEN_W / 2, 95, 7);
    } else {
        spr.setTextColor(statusColor, COLOR_BG);
        // Use large font for the number (show 1 decimal place)
        spr.drawFloat(co_ppm, 1, SCREEN_W / 2, 95, 7);
    }

    // Unit label
    spr.setTextColor(COLOR_UNIT, COLOR_BG);
    spr.setTextDatum(MC_DATUM);
    spr.drawString("ppm", SCREEN_W / 2, 132, 2);

    // --- Footer: peak value and thresholds ---
    spr.fillRect(0, SCREEN_H - 24, SCREEN_W, 24, COLOR_HEADER);
    spr.setTextColor(TFT_WHITE, COLOR_HEADER);
    spr.setTextDatum(TL_DATUM);

    String peakStr = "Peak: " + String(co_ppm_peak, 1) + " ppm";
    spr.drawString(peakStr, 8, SCREEN_H - 19, 2);

    spr.setTextDatum(TR_DATUM);
    spr.drawString("Limit: 5 ppm", SCREEN_W - 8, SCREEN_H - 19, 2);

    // Push sprite to display
    spr.pushSprite(0, 0);
}

void setup() {
    // Power on (required for display when USB not connected)
    pinMode(PIN_POWER_ON, OUTPUT);
    digitalWrite(PIN_POWER_ON, HIGH);

    // USB serial for debug output
    Serial.begin(115200);

    // ZE15-CO sensor on Serial1 (UART1)
    Serial1.begin(9600, SERIAL_8N1, PIN_SENSOR_RX, PIN_SENSOR_TX);

    // Button 2 to reset peak value
    pinMode(PIN_BUTTON_2, INPUT_PULLUP);

    // Initialize display
    tft.begin();
    tft.setRotation(1);  // Landscape, USB port on left
    tft.fillScreen(COLOR_BG);

#if defined(LCD_MODULE_CMD_1)
    for (uint8_t i = 0; i < (sizeof(lcd_st7789v) / sizeof(lcd_cmd_t)); i++) {
        tft.writecommand(lcd_st7789v[i].cmd);
        for (int j = 0; j < (lcd_st7789v[i].len & 0x7f); j++) {
            tft.writedata(lcd_st7789v[i].data[j]);
        }
        if (lcd_st7789v[i].len & 0x80) {
            delay(120);
        }
    }
#endif

    // Backlight on full
    ledcSetup(0, 2000, 8);
    ledcAttachPin(PIN_LCD_BL, 0);
    ledcWrite(0, 255);

    // Create sprite (full screen buffer for flicker-free drawing)
    spr.createSprite(SCREEN_W, SCREEN_H);
    spr.setTextDatum(MC_DATUM);

    Serial.println("CO Monitor started");
    Serial.println("ZE15-CO sensor on Serial1 (RX=" + String(PIN_SENSOR_RX) + ", TX=" + String(PIN_SENSOR_TX) + ")");

    // Initial battery reading and display
    readBattery();
    updateDisplay();
}

void loop() {
    // Read sensor data
    processSensorData();

    // Check for sensor timeout (no valid data for 5 seconds)
    if (lastReadingMs > 0 && (millis() - lastReadingMs > 5000)) {
        sensorTimeout = true;
    }

    // Button 2: reset peak value
    if (digitalRead(PIN_BUTTON_2) == LOW) {
        co_ppm_peak = co_ppm > 0 ? co_ppm : 0.0f;
        delay(200);  // Simple debounce
    }

    // Update display and battery every 500ms
    if (millis() - lastDisplayMs >= 500) {
        readBattery();
        updateDisplay();
        lastDisplayMs = millis();
    }

    delay(10);
}


// TFT Pin check
#if PIN_LCD_WR  != TFT_WR || \
    PIN_LCD_RD  != TFT_RD || \
    PIN_LCD_CS    != TFT_CS   || \
    PIN_LCD_DC    != TFT_DC   || \
    PIN_LCD_RES   != TFT_RST  || \
    PIN_LCD_D0   != TFT_D0  || \
    PIN_LCD_D1   != TFT_D1  || \
    PIN_LCD_D2   != TFT_D2  || \
    PIN_LCD_D3   != TFT_D3  || \
    PIN_LCD_D4   != TFT_D4  || \
    PIN_LCD_D5   != TFT_D5  || \
    PIN_LCD_D6   != TFT_D6  || \
    PIN_LCD_D7   != TFT_D7  || \
    PIN_LCD_BL   != TFT_BL  || \
    TFT_BACKLIGHT_ON   != HIGH  || \
    170   != TFT_WIDTH  || \
    320   != TFT_HEIGHT
#error  "Error! Please make sure <User_Setups/Setup206_LilyGo_T_Display_S3.h> is selected in <TFT_eSPI/User_Setup_Select.h>"
#error  "Error! Please make sure <User_Setups/Setup206_LilyGo_T_Display_S3.h> is selected in <TFT_eSPI/User_Setup_Select.h>"
#error  "Error! Please make sure <User_Setups/Setup206_LilyGo_T_Display_S3.h> is selected in <TFT_eSPI/User_Setup_Select.h>"
#error  "Error! Please make sure <User_Setups/Setup206_LilyGo_T_Display_S3.h> is selected in <TFT_eSPI/User_Setup_Select.h>"
#endif

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5,0,0)
#error  "The current version is not supported for the time being, please use a version below Arduino ESP32 3.0"
#endif
