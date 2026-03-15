# CO Monitor — Breathing Air Compressor Safety

A carbon monoxide (CO) monitor designed to be mounted at the air inlet of a breathing air compressor. It continuously measures CO concentration using a Winsen ZE15-CO electrochemical sensor module and displays real-time readings with color-coded warnings on the T-Display-S3's built-in 1.9" LCD.

The device is battery-powered (LiPo) and charges via the onboard USB-C connector.

## Purpose

Breathing air compressors draw ambient air, compress it, and store it in cylinders for use by divers, firefighters, or industrial workers. If the inlet air is contaminated with carbon monoxide — from nearby engines, generators, or other combustion sources — the compressed air becomes dangerous to breathe.

This monitor sits at the compressor inlet and provides a clear visual warning if CO levels exceed safe thresholds, allowing the operator to shut down the compressor before contaminated air enters the system.

The thresholds follow **EN 12021** (Respiratory equipment — Compressed gases for breathing apparatus), which sets the maximum allowable CO concentration at **5 ppm**.

## Hardware Requirements

| Component | Description |
|-----------|-------------|
| LilyGo T-Display-S3 | ESP32-S3 dev board with 1.9" ST7789 LCD (170x320) |
| ZE15-CO | Winsen electrochemical CO sensor module (UART output, 0–500 ppm, 0.1 ppm resolution) |
| LiPo battery | 3.7V single-cell LiPo (JST 1.25mm 2-pin connector, fits T-Display-S3 socket) |
| Hookup wire | 4 wires for sensor connection (recommended: 22 AWG silicone) |
| USB-C cable | For charging and initial flashing |
| Power switch (optional) | SS12D00 slide switch or similar, wired inline with battery positive wire |

## Wiring Diagram

### T-Display-S3 Pin Headers

The T-Display-S3 has **two 12-pin headers** (left and right) plus 4 small pads near the USB-C connector. Only the header pins are available for external wiring.

```
T-Display-S3 (top view, USB-C port at top)
Source: official LilyGo pinout diagram

                      USB-C
                   ┌────┴────┐
                   │         │
  Left Header      │         │      Right Header
  (active labels)  │         │      (active labels)
                   │         │
ADC1_CH0   3V ──[1]│         │[1]── GND
ADC1_CH1  GP01──[2]│         │[2]── GP43  CLK_OUT1
ADC1_CH2  GP02──[3]│         │[3]── GP44  CLK_OUT2
TOUCH03   GP03──[4]│         │[4]── GP18  U1_RXD ◄── Sensor TXD
SPI_CS    GP10──[5]│         │[5]── GP17  U1_TXD ──► Sensor RXD
SPI_D     GP11──[6]│         │[6]── GP21
SPI_CLK   GP12──[7]│         │[7]── GP16  ADC2_CH5
SPI_Q     GP13──[8]│         │[8]── NC
           NC ──[9]│         │[9]── NC
           NC──[10]│         │[10]─ GND
          GND──[11]│ [B1][B2]│[11]─ GND
           5V──[12]│         │[12]─ 3V
                   │ ┌─────┐ │
                   │ │ BAT │ │     LCD_BAT_VOLT = GPIO 04
                   │ └──┬──┘ │
                   │  G 3V   │     4 small pads near USB-C:
                   │  43 44  │     G=GND, 3V, GPIO43, GPIO44
                   └─────────┘

  [B1] = Boot button (GPIO 0)
  [B2] = IO14 button (GPIO 14)
  [BAT] = JST 1.25mm LiPo battery connector (underside)
```

**Internal pins (directly wired to LCD/touch, not on headers):**

| Pin | Function |
|-----|----------|
| GPIO 38 | LCD backlight (LCD_BL) |
| GPIO 39–42, 45–48 | LCD data bus D0–D7 |
| GPIO 5 | LCD reset (LCD_RES) |
| GPIO 6 | LCD chip select (LCD_CS) |
| GPIO 7 | LCD data/command (LCD_DC) |
| GPIO 8 | LCD write (LCD_WR) |
| GPIO 9 | LCD read (LCD_RD) |
| GPIO 15 | LCD power enable (must be HIGH) |
| GPIO 0 | Button 1 (BOOT) |
| GPIO 14 | Button 2 |
| GPIO 4 | Battery voltage ADC (LCD_BAT_VOLT) |
| GPIO 16 | Touch interrupt |
| GPIO 21 | Touch reset (also on right header pin 6) |

### ZE15-CO Sensor Module Pinout

The ZE15-CO has a **15-pin connector** in a two-column layout with 2.00mm pitch (not standard 2.54mm). Only 4 pins are needed for UART operation.

The pin diagram below matches **Fig 2** from the official Winsen ZE15-CO datasheet (v1.3). The number printed on the sensor label (e.g. WS170419115) is a production batch/serial number, not a different model.

```
ZE15-CO Module (bottom view, pins facing you)
From datasheet Fig 2:

              ┌─────────┐
              │   15     │
              │  14  ■   │
              │   13     │
              │  12      │
              │   11     │
         ■ 1  │  10      │
           2  │   9  ■   │
           3  │   8  ■   │  ← TXD (UART out)
         ■ 4  │   7  ■   │  ← RXD (UART in)
         ■ 5  │   6      │
              └──────────┘

  ■ = pins used in this project
```

| Pin | Name | Function | Connect? |
|-----|------|----------|----------|
| 1 | VOUT | 3.0V output | No |
| 2 | NC | No connection | No |
| 3 | Fault | Sensor fault output (1Hz, 10% duty cycle) | No |
| 4 | NC | No connection | No |
| 5 | GND | Ground | **Yes** |
| 6 | Reserved | — | No |
| 7 | RXD | UART data input (TTL 3V) | **Yes** |
| 8 | TXD | UART data output (TTL 3V) | **Yes** |
| 9 | Reserved | — | No |
| 10 | DAC | Analog voltage output (0.4–2.0V → 0–500 ppm) | No |
| 11 | NC | No connection | No |
| 12 | Reserved | — | No |
| 13 | Reserved | — | No |
| 14 | GND | Ground | No (use pin 5) |
| 15 | Vin | Power input: **5V–12V DC** (no reverse polarity protection) | **Yes** |

### Connection Diagram

```
    T-Display-S3                         ZE15-CO
    ────────────                         ───────

    5V   (left pin 12)  ───────────  Vin (pin 15)    [5V–12V input]
    GND  (right pin 1)  ───────────  GND (pin 5)
    GPIO 18 (right pin 4, U1_RXD) ─  TXD (pin 8)     [ESP RX ← Sensor TX]
    GPIO 17 (right pin 5, U1_TXD) ─  RXD (pin 7)     [ESP TX → Sensor RX]


    Full wiring overview:

    ┌─────────────────┐          ┌──────────────────┐
    │                 │   5V     │                  │
    │   T-Display-S3  ├──────────┤ Vin (pin 15)     │
    │                 │   GND    │                  │
    │   ESP32-S3      ├──────────┤ GND (pin 5)      │
    │                 │          │   ZE15-CO         │
    │   GPIO 18 (RX)  ├──────────┤ TXD (pin 8)      │
    │                 │          │                  │
    │   GPIO 17 (TX)  ├──────────┤ RXD (pin 7)      │
    │                 │          │                  │
    │   ┌───────────┐ │          └──────────────────┘
    │   │  1.9" LCD │ │
    │   └───────────┘ │
    │                 │
    │   [BTN1] [BTN2] │
    │                 │
    │   ┌─── ─ ─ ───┐ │
    │   │  LiPo bat  │ │         ┌──────────────────┐
    │   │  3.7V      ├─╫─────────┤ JST 1.25mm       │
    │   └─── ─ ─ ───┘ │         └──────────────────┘
    └─────────────────┘

    Optional power switch (inline with battery +):

    LiPo (+) ──[ SWITCH ]── JST connector (+) ── T-Display-S3
    LiPo (-) ───────────── JST connector (-) ── T-Display-S3
```

### Important Wiring Notes

- The ZE15-CO requires **5V–12V** on Vin (pin 15) — connect to the **5V pin** on the left header, **not** 3V3. The module has no reverse polarity protection.
- The sensor's UART operates at **0–3.0V logic levels**, which is safe for the ESP32-S3's 3.3V GPIOs.
- The sensor's **TXD (pin 8)** connects to the ESP32's **RX / GPIO 18** — this is a crossover connection.
- The sensor's **RXD (pin 7)** connects to the ESP32's **TX / GPIO 17**.
- The ZE15-CO connector has **2.00mm pin pitch** — it does not fit directly into a standard 2.54mm breadboard. Use jumper wires or a pitch adapter.
- Keep wires short (under 30 cm) to avoid UART signal degradation.
- The ZE15-CO draws approximately 12 mA during operation.
- The LiPo battery connects to the JST 1.25mm socket on the underside of the T-Display-S3.

## Software Setup

### Prerequisites

Install [PlatformIO](https://platformio.org/) — either as a VS Code extension or the CLI tool:

```bash
# CLI installation (if not using VS Code)
pip install platformio
```

### Clone the Repository

```bash
git clone https://github.com/Xinyuan-LilyGO/T-Display-S3.git
cd T-Display-S3
```

### Build Configuration

The `platformio.ini` already includes the `CO_Monitor` environment. To select it as the build target, ensure the following line is active (uncommented):

```ini
default_envs = CO_Monitor
```

Or build explicitly by specifying the environment:

```bash
pio run -e CO_Monitor
```

### Flashing the Device

1. Connect the T-Display-S3 to your computer via USB-C.

2. Build and upload:
   ```bash
   pio run -e CO_Monitor -t upload
   ```

3. If the device is not detected, put it into download mode:
   - Hold **Button 1** (GPIO 0 / BOOT)
   - Press and release the **Reset** button
   - Release **Button 1**
   - Run the upload command again

4. Monitor serial output (optional, for debugging):
   ```bash
   pio device monitor -b 115200
   ```

### Using Arduino IDE (Alternative)

If you prefer the Arduino IDE over PlatformIO:

1. Install **Arduino IDE 2.x**
2. In Board Manager, install **esp32 by Espressif** version **2.0.14** (do not use 3.x)
3. Select board: **ESP32S3 Dev Module**
4. Configure board settings:
   - USB CDC On Boot: **Enabled**
   - USB Mode: **Hardware CDC and JTAG**
   - Flash Size: **16MB**
   - Partition Scheme: **Huge APP (3MB No OTA/1MB SPIFFS)**
5. Copy the `lib/TFT_eSPI` folder into your Arduino libraries directory
6. Open `examples/CO_Monitor/CO_Monitor.ino`
7. Click Upload

## Display Layout

The display operates in landscape mode (320x170 pixels) with the USB-C port on the left:

```
┌──────────────────────────────────────────┐
│ CO MONITOR           ●    75%  [████▒▒] │  Header
├──────────────────────────────────────────┤
│░░░░░░░░░░░░░░░░ SAFE ░░░░░░░░░░░░░░░░░░│  Status banner (color-coded)
│                                          │
│                                          │
│               3.2                        │  Main reading (large font)
│               ppm                        │  Unit label
│                                          │
├──────────────────────────────────────────┤
│ Peak: 5.1 ppm                Limit: 5   │  Footer
└──────────────────────────────────────────┘
```

### Header Bar
- **Title**: "CO MONITOR" (top left)
- **Sensor indicator**: Green circle = receiving data, yellow circle = sensor fault reported, red circle = sensor timeout (>5 seconds without data)
- **Battery**: Percentage and fill-level icon; shows "USB" when running on USB power without battery

### Status Banner
Changes color and text based on current CO level:

| CO Level | Banner Color | Label | Meaning |
|----------|-------------|-------|---------|
| 0–5.0 ppm | **Green** | SAFE | Air meets EN 12021 breathing air standard |
| 5.1–9.0 ppm | **Yellow** | CAUTION | Approaching the limit — investigate source |
| 9.1–25.0 ppm | **Orange** | DANGER | Stop the compressor immediately |
| 25.1+ ppm | **Red** | CRITICAL | Shut down and move away from the area |

### Main Reading
Large font CO concentration in ppm with one decimal place (0.1 ppm resolution). Color matches the status banner. Displays `---` when no sensor data is available.

### Footer Bar
- **Peak**: Highest CO reading recorded since power-on (or last reset via Button 2)
- **Limit**: The safe threshold (5 ppm per EN 12021)

## Battery Information

The T-Display-S3 has a built-in LiPo charging circuit connected to the USB-C port.

| State | Behavior |
|-------|----------|
| USB connected + battery | Charges the battery; display shows percentage |
| USB connected, no battery | Runs on USB power; display shows "USB" |
| Battery only | Runs on battery; display shows percentage |
| Battery low (≤20%) | Battery icon turns red |
| Battery empty (~3.3V) | Device will shut down |

- Charging voltage: 4.2V (standard LiPo)
- The battery percentage is estimated from voltage (3.3V = 0%, 4.2V = 100%)
- Recommended battery: 3.7V LiPo with JST 1.25mm 2-pin connector, 500–2000 mAh

## Button Functions

| Button | Action |
|--------|--------|
| **Button 1** (GPIO 0) | Reserved (BOOT button — used for flashing) |
| **Button 2** (GPIO 14) | Reset peak CO value to current reading |

## ZE15-CO Sensor Details

### Sensing Element

The ZE15-CO module contains an ME2-CO electrochemical cell internally. The number printed on the sensor label (e.g. WS170419115) is a production batch/serial number. The module's conditioning circuit handles the raw cell signal — the external UART interface is identical across all production batches.

Product page: https://www.winsensor.com/product/842.html

### Communication Protocol

The sensor operates in **initiative upload mode** (default) at 9600 baud (8N1), sending a 9-byte packet approximately once per second:

| Byte | Description | Example Value |
|------|-------------|---------------|
| 0 | Start byte | `0xFF` |
| 1 | Gas type | `0x04` (CO) |
| 2 | Unit (ppm) | `0x03` |
| 3 | No. of decimal places | `0x01` (1 decimal) |
| 4 | Concentration high byte | `0x00` (bit 7 = sensor fault flag) |
| 5 | Concentration low byte | `0x05` |
| 6 | Full range high byte | `0x13` |
| 7 | Full range low byte | `0x88` |
| 8 | Checksum | `NOT(Byte1+...+Byte7) + 1` |

**CO concentration (ppm) = (low 5 bits of byte4 × 256 + byte5) × 0.1**

- Bit 7 (highest bit) of byte 4 is the **sensor fault flag**: `1` = sensor fault, `0` = normal
- Only the low 5 bits of byte 4 are used for the concentration value

Example from datasheet: byte4=`0x00`, byte5=`0x05` → (0×256+5)×0.1 = 0.5 ppm

### Sensor Specifications

| Parameter | Value |
|-----------|-------|
| Model | ZE15-CO |
| Detection range | 0–500 ppm |
| Resolution | 0.1 ppm |
| Response time | ≤30 seconds |
| Recovery time | ≤30 seconds |
| Preheating time | 30 seconds |
| Operating voltage | 5V–12V DC (Vin, pin 15) |
| Output | UART (TTL 3V) + analog voltage (0.4–2.0V) |
| UART baud rate | 9600, 8N1 |
| Sensor lifespan | 3–5 years (in air) |
| Operating temperature | -10°C to 55°C |
| Operating humidity | 15–90% RH (non-condensing) |
| Connector pitch | 2.00mm (not 2.54mm) |

### Warm-up Period

The ZE15-CO requires approximately **30 seconds** to preheat after power-on. During this period, readings may be inaccurate. The display will show readings as they arrive, but wait for the warm-up period to complete before relying on the readings for safety decisions. The datasheet recommends warming up for **at least 5 minutes** on first use.

## CO Safety Reference

| Standard / Source | CO Limit | Duration |
|-------------------|----------|----------|
| **EN 12021** (breathing air) | **5 ppm** | Continuous |
| OSHA TWA | 50 ppm | 8-hour average |
| OSHA Ceiling | 200 ppm | Never exceed |
| NIOSH REL | 35 ppm | 8-hour TWA |
| NIOSH IDLH | 1,200 ppm | Immediately dangerous to life/health |

This monitor uses the EN 12021 limit of 5 ppm as the safe threshold, which is the most conservative and appropriate for breathing air applications.

## Troubleshooting

### Display shows "---" and red sensor dot

- **No data from sensor.** Check wiring: sensor TXD (pin 8) → GPIO 18, sensor RXD (pin 7) → GPIO 17
- Verify the sensor is powered: **5V** on Vin (pin 15), GND on pin 5
- Wait at least 30 seconds for sensor preheat (5 minutes on first use)
- Open serial monitor (`pio device monitor -b 115200`) to check for debug output

### Display does not turn on

- Ensure `PIN_POWER_ON` (GPIO 15) is set HIGH — this is handled in code but verify the board is not in deep sleep
- Try a different USB-C cable (some cables are charge-only, no data)
- Put the board into download mode (hold Button 1 + press Reset) and reflash

### Battery percentage shows erratic values

- The ADC reading can fluctuate under load; this is normal
- If values seem too high, the battery may not be connected (>4.3V indicates USB power only)
- The voltage-to-percentage mapping is linear; actual LiPo discharge curves are non-linear, so the percentage is an approximation

### Upload fails

- Install the correct USB driver if needed (CP2102 or CH340, depending on board revision)
- Try download mode: hold **Button 1**, press **Reset**, release **Button 1**
- Ensure you are using ESP32 Arduino core version **2.0.14** (not 3.x)
- Check that the correct COM/tty port is selected

### Sensor reads 0.0 ppm constantly

- This may be correct — clean air typically has 0 ppm CO
- Test by briefly exposing the sensor to a known CO source (e.g., exhaust fumes at a safe distance)
- Check serial monitor for raw packet data to verify the sensor is communicating

### Sensor connector does not fit breadboard

- The ZE15-CO uses **2.00mm pin pitch**, not the standard 2.54mm. Solder wires directly to the needed pins (5, 7, 8, 15) or use a 2.00mm pitch breakout adapter.

## Project Structure

```
examples/CO_Monitor/
├── CO_Monitor.ino     Main sketch
├── pin_config.h       Pin definitions
└── README.md          This file
```

## License

This project is part of the [T-Display-S3](https://github.com/Xinyuan-LilyGO/T-Display-S3) example collection.
