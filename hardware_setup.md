# Hardware Setup

## ESP32 pins

| Component | Signal | GPIO |
|---|---|---|
| Filling tank HC-SR04 | TRIG / ECHO | 5 / 18 |
| Source tank HC-SR04 | TRIG / ECHO | 19 / 23 |
| Relay | IN1 / IN2 | 26 / 27 |
| Vibration sensor | OUT | 32 |
| LCD I2C | SDA / SCL | 21 / 22 |
| PZEM | TX → GPIO 16, RX ← GPIO 17 | |

## Before powering up

1. **HC-SR04 ECHO:** divider to ≤ 3.3 V (for example 1 kΩ series + 2 kΩ to GND). Measure it.
2. **PZEM:** identify the exact V4.0 10 A interface board, its TTL level and supply. Confirm it with a multimeter before connecting it to the ESP32. Check wiring against the manufacturer's documentation.
3. **LCD backpack:** if the I2C lines are pulled up to 5 V, use a level shifter or change the pull-ups.
4. **Relay module:** confirm active-low or active-high and logic-level compatibility; set `RELAY_ACTIVE_LOW`.
5. **Vibration sensor:** note idle and vibrating output levels; set `VIBRATION_ACTIVE_LEVEL`. A shock sensor on the pump body may trigger while the pump runs normally. Tune its sensitivity.
6. **Ultrasonic mounting:** at least 5 cm above full level, pointing straight down, away from walls and pipes. Set `SENSOR_OFFSET_CM`.
7. Common ground between the ESP32, relay module and sensors where required.

## Mains side

Design and wiring by a qualified electrician only. See [safety_information.md](safety_information.md) and [../diagrams/motor_protection_diagram.md](../diagrams/motor_protection_diagram.md).
