# ESP32 GPS Logger

ESP32 GPS logger with interrupt-driven logging, OLED display, and microSD storage.
Final project for the Hardware System course (presentation: 7 December 2026).

**Author:** นาย จิรณัฏฐ์ เวียงเจริญ (รหัสนิสิต 6733031821) | **Collaboration:** none (individual project)

## Overview

A portable GPS logger built on an ESP32 and a u-blox NEO-6M GPS module. It records
position, altitude, speed and satellite count to a microSD card as CSV, shows live
status on a small OLED, and includes a Python tool that converts the log into a KML
file so the route can be viewed in Google Earth.

The firmware also has a **mock GPS mode** that simulates a walking path, so the
whole system can be demonstrated indoors where a real GPS fix is not available.

## Features

- Periodic position logging to microSD (CSV) every 5 seconds
- Live OLED display: logging state, satellites, coordinates, speed, distance, point count
- Single-button control (on-board BOOT button)
  - Short press: save a waypoint
  - Hold 1 second: start / stop logging
- Trip statistics: cumulative distance, current and maximum speed
- Mock GPS mode for indoor demos and testing
- `csv_to_kml.py` converts logs to KML (route line, Start/End, waypoints)

## Interrupts

| Source | Type | What it does |
|---|---|---|
| Hardware timer | Timer interrupt (every 5 s) | Sets a flag that triggers one logging sample |
| BOOT button (GPIO0) | External GPIO interrupt (CHANGE) | Debounced press/release detection for waypoint and start/stop |

ISRs only set flags and timestamps. All SD writes, GPS parsing and display updates
happen in the main loop, which keeps the ISRs short and safe.

## Hardware

| Part | Notes |
|---|---|
| ESP32 DevKit, 30-pin, USB Type-C | ESP32-WROOM-32 |
| u-blox NEO-6M GPS module with antenna | UART, 9600 baud, no PPS pin |
| microSD card module (SPI, 6-pin) | Card formatted as FAT32 |
| OLED 0.91" 128x32, I2C (SSD1306) | Address 0x3C |
| Jumper wires, female-to-male, 20 cm | |
| microSD card | 32 GB |

## Build and upload

Requires VS Code with the PlatformIO extension.

1. Open the project folder in VS Code.
2. Edit `src/config.h` if needed:
   - `USE_MOCK_GPS 1` = simulated GPS, `0` = real GPS
   - `OLED_HEIGHT` = 32 for a 128x32 display, 64 for 128x64
3. Click Build, then Upload (hold the BOOT button during "Connecting..." if upload fails).
4. Open the Serial Monitor at 115200 baud to see log lines.

## Log format

```
type,datetime,lat,lon,alt_m,speed_kmph,sats
TRK,2026-12-07 13:00:00,13.738400,100.532500,5.0,6.0,8
WPT,2026-12-07 13:00:12,13.738950,100.532380,5.0,6.5,8
```

`TRK` is a regular track point, `WPT` is a waypoint. Time is UTC as reported by GPS.

## View the route in Google Earth

```bash
python tools/csv_to_kml.py sample_data/sample.csv
```

This creates `sample_data/sample.kml`. Import it at https://earth.google.com/web
(Projects > Import KML file from computer). The script uses only the Python
standard library.

## Project structure

```
esp32-gps-logger/
├── src/
│   ├── main.cpp          firmware
│   └── config.h          pins and settings
├── tools/
│   └── csv_to_kml.py     CSV to KML converter
├── sample_data/          example CSV and KML
├── platformio.ini
└── README.md
```

## References

1. Random Nerd Tutorials, "ESP32 with NEO-M8N GPS Module: GPS Logger and Display on Google Earth", https://randomnerdtutorials.com/esp32-neo-m8n-gps-logger-google-earth/
2. Random Nerd Tutorials, "ESP32: Guide for MicroSD Card Module using Arduino IDE", https://randomnerdtutorials.com/esp32-microsd-card-arduino/
3. M. Hart, TinyGPSPlus library, https://github.com/mikalhart/TinyGPSPlus
4. Espressif Systems, ESP32 Technical Reference Manual
5. u-blox, NEO-6 series data sheet