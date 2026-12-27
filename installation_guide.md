# Installation Guide

1. Install the Arduino IDE.
2. *File → Preferences → Additional boards manager URLs*: add `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
3. *Boards Manager*: install **esp32 by Espressif Systems**. Select **DOIT ESP32 DEVKIT V1**.
4. *Library Manager*: install **PZEM004Tv30** (Jakub Mandula) and **LiquidCrystal_I2C**.
5. Open `src/Smart_Water_Pump_Monitor/Smart_Water_Pump_Monitor.ino`.
6. Copy `secrets.example.h` to `secrets.h` in the same folder; set `AP_PASSWORD`.
7. Upload (hold **BOOT** if the upload doesn't start). Open Serial Monitor at 115200.
8. Connect to Wi-Fi `PumpMonitor-ESP32` and open `http://192.168.4.1`.

If the LCD library gives compile errors with your ESP32 core version, try another `LiquidCrystal_I2C` fork built for ESP32. The sketch has not been compiled by the repository author.
