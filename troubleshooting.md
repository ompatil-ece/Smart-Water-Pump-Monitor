# Troubleshooting

| Symptom | Likely causes and checks |
|---|---|
| PZEM voltage/current `NAN`, fault "PZEM COMMUNICATION" | TX/RX swapped; wrong GPIO; interface board unpowered; TTL level; baud 9600; module address; PZEM needs mains on its measurement side to respond. Test the PZEM alone with an example sketch |
| Tank reads 0 % when full-ish | Sensor in dead zone (< 2–3 cm); set `SENSOR_OFFSET_CM`; mount sensor higher |
| Tank readings jump | Divider wrong; echo off walls or pipes; unstable power; mount firmly pointing straight down |
| "SENSOR ERROR" fault | No echo for 3 reads: wiring, ECHO divider, 5 V supply to HC-SR04 |
| Vibration always DETECTED | Wrong polarity (`VIBRATION_ACTIVE_LEVEL`), sensitivity pot too high, floating pin, sensor mounted on pump |
| Pump won't start | See "Start permitted" on the dashboard: fault, no PZEM data, electrical limits, sensor error, vibration, source low, tank full, or restart delay (30 s after stop or boot) |
| Relay works backwards | Toggle `RELAY_ACTIVE_LOW` |
| Relay clicks at boot | Check the module's pull-up/JD-VCC wiring; fix before connecting the contactor |
| LCD blank | Try `LCD_ADDR` 0x3F; contrast pot; 5 V to the backpack |
| Can't open dashboard | Joined the correct hotspot? Max 2 clients; use `http://` not `https://`; disable mobile data on the phone |
| Pump trips on every start | Starting current may exceed `MAX_CURRENT`; check with a clamp meter before changing limits |
| Compile error: `secrets.h` missing | Copy `secrets.example.h` to `secrets.h` |
| Compile error in LCD or PZEM library | Check library versions against your ESP32 core; try another fork |
