# ESP32 Fingerprint Authentication System

Complete fingerprint authentication system with LCD display and dual operation modes. Fingerprints are stored directly in the sensor's flash memory (up to 127 templates).

## Features

✅ Dual mode: Register & Verify  
✅ 16x2 LCD real-time feedback  
✅ Auto-verification with LED indicators  
✅ Debounced buttons & error handling  
✅ Stores fingerprints in sensor's non-volatile memory

## Hardware

- ESP32 Dev Board
- AS608/R307 Fingerprint Sensor
- 16x2 I2C LCD (PCF8574)
- 2x Push Buttons
- Green & Red LEDs
- 2x 220Ω Resistors

## Wiring

| Component      | ESP32 GPIO |
| -------------- | ---------- |
| Fingerprint RX | 16         |
| Fingerprint TX | 17         |
| LCD SDA        | 21         |
| LCD SCL        | 22         |
| Mode Button    | 4          |
| Action Button  | 5          |
| Green LED      | 2          |
| Red LED        | 15         |

## Quick Start

### PlatformIO

```bash
pio run --target upload
```

### Arduino IDE

1. Install libraries: `Adafruit Fingerprint Sensor`, `LiquidCrystal_I2C`
2. Rename `.cpp` to `.ino`
3. Upload to ESP32

## Usage

**VERIFY Mode** (default): Place finger → Auto-verify  
**REGISTER Mode**: Press MODE button → ACTION button → Enter ID (1-127) via Serial Monitor → Follow prompts

### Controls

- **MODE Button**: Toggle Register/Verify
- **ACTION Button**: Start registration

### LED Feedback

- **Green**: Success (3 blinks) / Mode changed (1 blink)
- **Red**: Error (3 blinks) / Sensor error (continuous)

## Troubleshooting

**Sensor Error**: Check wiring, ensure TX/RX not swapped  
**LCD Blank**: Try I2C address 0x3F instead of 0x27  
**No Detection**: Clean sensor, ensure full finger coverage

## Storage

Fingerprints are stored in the **sensor's flash memory**, not the ESP32. They persist through power loss and don't require external storage.
