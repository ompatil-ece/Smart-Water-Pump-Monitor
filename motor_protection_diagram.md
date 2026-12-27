# Motor Protection Block Diagram

This is a **block diagram**, not a mains electrical schematic. The mains circuit must be designed by a qualified electrician, including protection ratings, wire sizes, earthing and the PZEM current-path arrangement.

```mermaid
flowchart LR
  MAINS[AC mains] --> MCB[MCB] --> RCD[RCCB / RCBO] --> PZ[PZEM-004T 10A measurement]
  PZ --> CON[Motor-rated contactor] --> OL[Overload protection] --> PUMP[1/2 HP pump]
  ESP[ESP32] --> REL[Relay module ch.1] --> COIL[Contactor coil]
  ESTOP[Emergency stop, normally closed] --- COIL
  OLC[Overload trip contact] --- COIL
```

Intended protection layers: MCB (short circuit), RCCB/RCBO (earth leakage), overload relay (motor overload), physical emergency stop, and firmware protection (voltage, current, level, vibration, communication). Firmware is only one layer.

Check that the PZEM-004T 10 A module's rating and installation instructions allow the motor load to pass through it. If not, use a suitable measurement arrangement.
