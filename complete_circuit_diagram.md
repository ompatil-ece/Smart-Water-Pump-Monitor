# System Block Diagram

A block-level view of the whole system, **not** a detailed circuit schematic. For a full schematic, draw one from your verified wiring (for example in KiCad or Fritzing) and save it here as `complete_circuit_diagram.png`.

```mermaid
flowchart LR
  PHONE[Phone / laptop] -- "Wi-Fi 192.168.4.1" --> ESP[ESP32 hotspot + web server]
  US1[HC-SR04 filling tank] --> ESP
  US2[HC-SR04 source tank] --> ESP
  VIB[Vibration sensor] --> ESP
  PZ[PZEM-004T V4.0 10A] -- UART --> ESP
  ESP -- I2C --> LCD[16x2 LCD]
  ESP --> REL[Relay ch.1] --> CON[Contactor] --> PUMP[Pump]
```
