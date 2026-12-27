# ESP32 Signal Wiring Diagram

Signal-level connections only. Verify all voltage levels before connecting (see the README).

```mermaid
flowchart LR
  subgraph ESP32[ESP32 DevKit V1]
    G5[GPIO5 TRIG]; G18[GPIO18 ECHO]
    G19[GPIO19 TRIG]; G23[GPIO23 ECHO]
    G26[GPIO26]; G27[GPIO27]
    G32[GPIO32]
    G21[GPIO21 SDA]; G22[GPIO22 SCL]
    G16[GPIO16 RX2]; G17[GPIO17 TX2]
  end
  G5 --> US1[HC-SR04 filling tank]
  US1 -- "ECHO 5V → divider ≤3.3V" --> G18
  G19 --> US2[HC-SR04 source tank]
  US2 -- "ECHO 5V → divider ≤3.3V" --> G23
  G26 --> R1[Relay IN1 → contactor coil]
  G27 --> R2[Relay IN2 unused]
  VIB[Vibration sensor OUT] --> G32
  G21 <--> LCD[16x2 I2C LCD]
  G22 <--> LCD
  PZ[PZEM-004T V4.0 TX] -- "check TTL level" --> G16
  G17 -- "check TTL level" --> PZ2[PZEM RX]
```

Echo divider (typical): ECHO → 1 kΩ → GPIO, GPIO → 2 kΩ → GND (about 3.3 V). Measure to confirm.
