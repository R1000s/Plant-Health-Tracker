# Plant Health Tracker

A portable soil health monitoring device built as part of a university
engineering group project, aligned with the Earthshot Prize —
**Protect and Restore Nature** category.

The device reads five plant health metrics and displays them on a 16x2
LCD with LED and buzzer alerts. This repo contains the prototype firmware
and companion web app.

---

## Repo Structure

| Folder | Contents |
|--------|----------|
| `/firmware` | ESP32 Arduino sketch — pot-based prototype simulation |
| `/app` | Web application |
| `/real-world` | Planned: RS485 Modbus integration with 7-in-1 soil sensor |
| `/images` | Wiring diagrams and build photos |
| `/enclosure` | STL files for 3D-printed enclosure |

---

## Prototype Hardware

The prototype uses **potentiometers to simulate** the five sensor readings
from a real 7-in-1 RS485 soil sensor. This lets us demonstrate all display
modes and alert logic on real hardware before the sensor arrives.

| Component | Role |
|-----------|------|
| ESP32 DevKit V1 (30-pin) | Microcontroller |
| Diymore screw terminal breakout | Clean wiring base |
| I2C LCD 16x2 (`0x27`) | Live readout display |
| Potentiometer × 3 | Simulate Good / Okay / Bad readings |
| Green / Yellow / Red LED | Health status indicators |
| Buzzer | Audio alert on bad reading |
| Mode button | Cycle through 5 display modes |
| 18650 + TP4056 + MT3608 | Battery power with USB-C charging |
| PLA 3D-printed enclosure | Houses all electronics |

### Wiring

| ESP32 Pin | Component |
|-----------|-----------|
| IO21 | LCD SDA |
| IO22 | LCD SCL |
| IO23 | Mode button (INPUT_PULLUP) |
| IO17 | Green LED |
| IO18 | Yellow LED |
| IO19 | Red LED |
| IO16 | Buzzer |
| IO33 | POT1 — Good scenario |
| IO32 | POT2 — Okay scenario |
| IO35 | POT3 — Bad scenario |

> LCD must be powered from **VIN (5V)** — 3.3V causes a dim display.

See `/images` for the full wiring diagram.

---

## Display Modes

Press the mode button to cycle through 5 sensor readouts:

| Mode | Metric | Good | Okay | Bad |
|------|--------|------|------|-----|
| 0 | Temperature (°C) | 18–26 | 27–35 | 36–45 |
| 1 | Moisture (%) | 40–65 | 20–39 | 0–15 |
| 2 | EC (µS/cm) | 200–800 | 801–1500 | 1501–2500 |
| 3 | NPK (mg/kg) | N:50–150 P:30–80 K:100–200 | lower | much lower |
| 4 | pH | 6.0–7.0 | 5.0–5.9 | 3.5–4.9 |

The highest pot above threshold wins. Red LED + 3-tone buzzer fires on a
bad reading.

---

## Team

| GitHub | Role | Contribution |
|--------|------|--------------|
| [@R1000s](https://github.com/R1000s) | Electrical & Electronic Engineering | Firmware, Circuit design, Web App |
| [@MaxT360](https://github.com/MaxT360) | Electrical & Electronic Engineering | PCB design & fabrication |
| [@wyattrruiz-imakestuff](https://github.com/wyattrruiz-imakestuff) | Mechanical Engineering | Enclosure design & fabrication |
| [@lillyharris-printings](https://github.com/lillyharris-printings) | Mechanical Engineering | Enclosure design & 3D-Printing |
| *(name)* | Mechanical Engineering | Enclosure design & fabrication |
| *(name)* | Design Engineering | Web App |
