# ESP32 Smart Water Pump Monitoring and Control System

An IoT-based water pump monitoring and automation system using ESP32, ultrasonic water-level sensors, PZEM electrical monitoring, vibration detection, an LCD display, and a real-time Wi-Fi dashboard.

> ⚠️ **Work in progress, not fully tested, not certified motor protection.** This project switches a mains-powered motor. Read [documentation/safety_information.md](documentation/safety_information.md) before connecting anything to mains. Mains wiring must be designed and verified by a qualified electrician.

## Development status (honest summary)

- The developer reports the ESP32 hotspot and dashboard server start correctly.
- During an earlier test (motor **not** connected), the PZEM returned `NAN` for voltage and current, the tank readings were unstable, and the vibration sensor read "DETECTED" continuously. These hardware problems are **not yet resolved**.
- The firmware in this repo has been reviewed and changed since that test (see [Firmware changes](#firmware-changes)). **It has not been compiled or run on hardware by the repository author.** No other test results are claimed.

## Features

- ESP32 creates its own Wi-Fi hotspot, no home Wi-Fi needed
- Voltage, current, power, energy, frequency and power factor (PZEM-004T V4.0)
- Two tank levels (%) and distances (cm), HC-SR04 ×2
- Vibration detection with latched fault
- Automatic mode with hysteresis, plus manual mode (protections stay active in both)
- 16×2 I2C LCD with four rotating pages
- Responsive dashboard, 1 s refresh, with tank bars and fault highlighting

## Hardware

| # | Component |
|---|---|
| 1 | ESP32 DevKit V1 (30-pin) |
| 2 | PZEM-004T V4.0, 10 A model |
| 3 | 2× HC-SR04 ultrasonic sensors |
| 4 | 5 V 2-channel relay module (only channel 1 used, for contactor control) |
| 5 | Digital vibration sensor module |
| 6 | 16×2 LCD with I2C backpack |
| 7 | ½ HP AC water pump |
| 8 | Motor-rated contactor |
| 9 | MCB and RCCB/RCBO protection |
| 10 | Overload protection |
| 11 | Regulated power supply, wires, accessories |

The pump must be switched by the contactor with overload protection. The PCB relay only controls the contactor coil.

## Pin configuration

| Component | Signal | ESP32 GPIO |
|---|---|---|
| Filling tank HC-SR04 | TRIG | 5 |
| Filling tank HC-SR04 | ECHO | 18 (via divider) |
| Source tank HC-SR04 | TRIG | 19 |
| Source tank HC-SR04 | ECHO | 23 (via divider) |
| Relay ch. 1 (pump contactor) | IN1 | 26 |
| Relay ch. 2 (unused, held OFF) | IN2 | 27 |
| Vibration sensor | OUT | 32 |
| LCD | SDA / SCL | 21 / 22 |
| PZEM | TX → ESP32 RX2 | 16 |
| PZEM | RX ← ESP32 TX2 | 17 |

**Voltage levels (verify with a multimeter before connecting):**
- HC-SR04 ECHO is 5 V. ESP32 pins are not 5 V tolerant. Use a divider (for example 1 kΩ in series, 2 kΩ to GND) and confirm the pin sees ≤ 3.3 V.
- Check the PZEM TTL signal level and adapt if needed. Do not assume all PZEM V4.0 interface boards are wired the same.
- Check the LCD backpack's I2C pull-up voltage; use a level shifter if the lines are pulled to 5 V.
- Verify relay input polarity and logic-level compatibility.
- Common ground where the interfaces require it.

Diagrams: [diagrams/](diagrams/). They are block and signal diagrams, **not** a mains electrical schematic.

## Working principle

**Water level:** `Level % = ((Tank Height + Sensor Offset − Distance) / Tank Height) × 100`, clamped to 0–100. Tank height = 30 cm. Sensor offset defaults to 0 (sensor exactly at the 100% level).

> HC-SR04 cannot measure closer than about 2–3 cm. With offset 0, levels above roughly 90% fall in its dead zone and read as an error. Mount each sensor **at least 5 cm above the full-water level** and set `SENSOR_OFFSET_CM` to that height.

**Protection (latched faults; pump forced OFF):**

| Condition | Fault |
|---|---|
| Voltage < 200 V / > 250 V | UNDER / OVER VOLTAGE |
| Current > 5 A | OVER CURRENT |
| 3 failed PZEM reads in a row | PZEM COMMUNICATION |
| 3 failed ultrasonic reads in a row | FILL / SOURCE SENSOR ERROR |
| Vibration for 3 samples (1.5 s) | VIBRATION DETECTED |
| Source tank ≤ 10 % while running | SOURCE TANK LOW |

The limits are examples. Set them from the motor nameplate and electrical design. NaN readings are never treated as safe.

**Automatic mode:** start when the filling tank ≤ 20 % and the source tank > 10 %; stop at ≥ 95 %. A 30 s minimum-off delay applies after any stop and after boot to avoid rapid restarts.

**Manual mode:** the dashboard can start or stop the pump, but start is refused while any protection condition exists, and the 95 % / 10 % level stops still apply. **Pump OFF** also switches to manual mode, so auto mode doesn't restart the pump.

**Fault reset:** allowed only when PZEM data, sensors, voltage/current and vibration are all valid and within limits.

## Setup

1. Install the [Arduino IDE](https://www.arduino.cc/en/software), then the ESP32 board package (Espressif Systems) via Boards Manager. Select **DOIT ESP32 DEVKIT V1** (`esp32:esp32:esp32doit-devkit-v1`).
2. Install libraries (Library Manager): **PZEM004Tv30** (Jakub Mandula) and **LiquidCrystal_I2C**. `WiFi`, `WebServer` and `Wire` are built in.
3. Open `src/Smart_Water_Pump_Monitor/Smart_Water_Pump_Monitor.ino`.
4. In the same folder, copy `secrets.example.h` to `secrets.h` and set `AP_PASSWORD` (8+ characters). It is git-ignored.
5. Check `LCD_ADDR` (0x27 or 0x3F), `RELAY_ACTIVE_LOW`, `VIBRATION_ACTIVE_LEVEL` and the limits at the top of the sketch.
6. Upload. Serial Monitor at **115200** baud.
7. On a phone or laptop join Wi-Fi **PumpMonitor-ESP32** (password from your `secrets.h`; at most 2 clients) and open **http://192.168.4.1**.

More detail: [documentation/installation_guide.md](documentation/installation_guide.md).

## Testing procedure (do in this order, motor disconnected)

1. Test the PZEM alone. Confirm valid voltage/current with no load.
2. Check relay polarity, and that it stays OFF at power-up, reset and communication loss.
3. Check each ultrasonic sensor for stable readings and correct tank assignment.
4. Check the vibration sensor polarity with the motor off, then on.
5. Check LCD address and all four pages.
6. Check faults latch, block manual start, and clear only via reset when valid.
7. Only then, with a qualified electrician, test contactor and overload with a safe load.

Record your own results in this README. None are recorded yet.

## Firmware changes

Changes made to the supplied sketch, and why:

- Pump-OFF and start-blocked messages printed only on change (they printed on every loop pass before).
- Protection checks run every loop in both modes (manual mode cannot bypass them); manual mode also stops at 95 % / 10 %.
- Start refused while the pump is in the 30 s restart delay; dashboard shows the reason.
- Ultrasonic: one bad reading no longer latches a fault; light smoothing; `SENSOR_OFFSET_CM` added for the sensor dead zone.
- Vibration needs 3 consecutive samples before faulting.
- PZEM: further reads skipped when the first one fails (each could block ~100 ms).
- Wi-Fi password moved to `secrets.h`; max 2 clients; password length checked at compile time.
- Control endpoints are POST, not GET.
- Dashboard: shows `--` for null values, tank bars, colour status, command feedback, "start permitted" field.

## Troubleshooting

See [documentation/troubleshooting.md](documentation/troubleshooting.md).

## Known limitations and future improvements

- No authentication beyond the Wi-Fi password; anyone joining the hotspot can control the pump.
- If the ESP32 hangs while the relay is ON the relay stays ON. A hardware watchdog and independent hardware protection (overload, float switch, E-stop) are needed.
- Motor starting current may exceed 5 A or even the PZEM's 10 A rating; verify with the motor and a clamp meter.
- Future: hardware watchdog, EEPROM-stored settings, settings page, data logging, OTA updates, authentication, event log.

## License

MIT, see [LICENSE](LICENSE).
