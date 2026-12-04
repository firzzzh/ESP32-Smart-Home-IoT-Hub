# ESP32 Smart Home IoT Hub

A Wi-Fi-enabled Smart Home automation and security prototype built with an **ESP32** and a responsive **IoT Web Dashboard** (with an offline browser simulator).

## Core Features
- **Climate Control (`DHT11` + `L298N` + `BO Motor`):** Auto-triggers cooling fan at **≥ 30.0 °C**.
- **Smart Lighting (`LM393 LDR` + `LED`):** Auto-switches room light ON in the dark (`DO = HIGH`).
- **Touchless Door Lock (`IR Sensor` + `SG90 Servo`):** Hand-wave or web unlock (`90°`) with 3-second auto-lock (`0°`).
- **Perimeter Alarm (`HC-SR04 Ultrasonic` + `Buzzer`):** Sounds alarm when armed and distance is **< 20 cm**.
- **Appliance Switching (`2-Channel Relay`):** Independent Active-LOW DC load switching via web UI.

## Repository Structure
```text
├── firmware/esp32_smart_home/esp32_smart_home.ino   # ESP32 Arduino sketch
├── web/index.html                                   # Web dashboard & simulator
├── docs/circuit_diagram.html                        # Interactive circuit diagram
└── README.md
```

## ESP32 GPIO Pinout

| Component | ESP32 Pin | Notes |
| :--- | :---: | :--- |
| **DHT11 Sensor** | `GPIO 4` | `VCC` → `3.3V`, `GND` → `GND` |
| **LM393 LDR (`DO`)** | `GPIO 34` | `VCC` → `3.3V`, `GND` → `GND` (`HIGH` = Dark) |
| **Room LED (`220Ω`)** | `GPIO 2` | Anode → `GPIO 2` via `220Ω`; Cathode → `GND` |
| **HC-SR04 Ultrasonic** | `TRIG 5` / `ECHO 18` | `VCC` → `5V`; use `1kΩ + 2kΩ` divider on `ECHO` |
| **Piezo Buzzer** | `GPIO 23` | `+` → `GPIO 23`; `-` → `GND` |
| **IR Obstacle Sensor** | `GPIO 19` | `VCC` → `3.3V`, `GND` → `GND` (Active-LOW) |
| **SG90 Servo** | `GPIO 13` | `50 Hz` PWM; `VCC` → Ext `5V`; Common `GND` |
| **L298N + BO Motor** | `ENA 32, IN1 27, IN2 14` | Remove `ENA` jumper (outer pin only); Common `GND` |
| **2-Channel Relay** | `IN1 25` / `IN2 26` | `VCC` → `5V`, `GND` → `GND` (Active-LOW DC loads) |

## Quick Start
1. **Firmware:** Open `firmware/esp32_smart_home/esp32_smart_home.ino` in Arduino IDE, install **DHT sensor library** (Adafruit), set your 2.4 GHz `ssid` and `password`, and upload.
2. **Dashboard:** Open `web/index.html` in a browser, switch to **Live ESP32 Mode**, enter the Serial Monitor IP, and click **Connect**.