# 🛰️ ESP32 GPS Telemetry Display (U8G2 OLED + TinyGPS++)

### 🚀 Overview

This project reads live telemetry from a **NEO-6M GPS module** using an **ESP32**, and displays it on a **128×64 OLED (SH1106)** screen with a sleek, spacecraft-style interface.
It cycles between multiple clean telemetry screens — coordinates, altitude, time/date, and satellite info — while logging detailed data over serial in real time.

---

## 🧰 Hardware Setup

| Component                     | Connection / Notes                                |
| ----------------------------- | ------------------------------------------------- |
| **ESP32**                     | Any 3.3V-compatible dev board (e.g., NodeMCU-32S) |
| **GPS Module (NEO-6M)**       | TX → **GPIO16**, RX → **GPIO17**                  |
| **OLED Display (SH1106 I2C)** | SDA → **GPIO21**, SCL → **GPIO22**                |
| **Power**                     | 3.3V and GND shared across modules                |

> ⚠️ **Important:** Cross-connect GPS UART — **TX → RX**, **RX → TX**.
> The GPS requires clear view of the sky for a valid fix.

---

## 🧩 Software Stack

| Library                    | Purpose                          |
| -------------------------- | -------------------------------- |
| **TinyGPSPlus**            | Parses NMEA data from NEO-6M     |
| **U8g2lib**                | OLED graphics and fonts          |
| **Wire (I²C)**             | Communication with display       |
| **Arduino Core for ESP32** | MCU runtime and serial interface |

---

## 📜 Features

✅ **Cool spacecraft-inspired OLED UI**

* Smooth transitions between four screens
* Minimalistic, modern headers
* Simple 🛰️ satellite icon
* Clean typography and balanced padding

✅ **Multiple Data Screens**

| Screen          | Data Displayed                       |
| --------------- | ------------------------------------ |
| **Coordinates** | Latitude & Longitude                 |
| **Flight Data** | Altitude (m)                         |
| **Time (IST)**  | Converted from UTC +5:30             |
| **Satellites**  | Active satellite count & visual icon |

✅ **Serial Telemetry Logging**
Prints a structured telemetry block every 2 seconds:

```
========== TELEMETRY LOG ==========
State: 3 | Fix: YES | Sats: 7
Latitude:  XX.XXXXXX
Longitude: YY.YYYYYY
Altitude:  999.99 m
Date (IST): DD/MM/YYYY
Time (IST): HH:MM:SS
===================================
```

---

## ⚙️ How It Works

### 🧭 State Machine

| State       | Description                     |
| ----------- | ------------------------------- |
| `INIT`      | Boot animation and system check |
| `SEARCHING` | GPS signal acquisition spinner  |
| `LOCKED`    | Rotating telemetry screens      |
| `NO_SIGNAL` | Lost or no data from GPS        |

### 🔁 Screen Rotation

Every **3.5 seconds**, the display automatically switches between telemetry pages while maintaining real-time GPS updates.

---

## 🖥️ Setup in PlatformIO (VS Code)

1. Create a new **PlatformIO project** for your ESP32 board.
2. Add the following to your `platformio.ini`:

   ```ini
   [env:nodemcu-32s]
   platform = espressif32
   board = nodemcu-32s
   framework = arduino
   monitor_speed = 115200
   lib_deps =
     mikalhart/TinyGPSPlus
     olikraus/U8g2
   ```
3. Paste the provided `main.cpp` into the `src/` folder.
4. Connect your hardware and upload the sketch.
5. Open the **Serial Monitor** (115200 baud) to view telemetry logs.

---

## 🛰️ Demo Flow

**Boot → Searching → Lock → Telemetry Carousel → Serial Log**

Each cycle delivers live GPS data and time updates, creating a sleek satellite-style real-time telemetry display.

---

### 🧑‍💻 Author

**Project by:** *Pradhan Sagar K*
**Language:** C++ (Arduino / PlatformIO)

---
