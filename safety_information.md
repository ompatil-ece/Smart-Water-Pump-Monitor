# Safety Information

**Mains voltage can kill.** All mains wiring must be designed, installed and verified by a qualified electrician.

This software is **not** certified motor protection.

## Requirements

- The motor is switched by a properly rated **contactor** with **overload protection**. The relay module only drives the contactor coil, and its contact rating must suit the coil.
- Fit **MCB and RCCB/RCBO** protection upstream.
- Add a physical **emergency stop** and, ideally, an independent float or level cut-off. Do not rely on the ESP32 as the only protection.
- **If the ESP32 hangs or crashes while the relay is ON, the relay stays ON.** Hardware protection must cover this.
- Confirm the relay is **OFF at power-up, reset and communication loss** with the motor disconnected.
- **PZEM 10 A model:** check its rating, wiring and installation instructions against the motor circuit. Do not route a motor circuit through a measurement module unless its rating and instructions explicitly allow it. Motor starting current can be several times the running current, so measure it.
- Software limits (200 V, 250 V, 5 A) are examples. Set them from the motor nameplate.
- Keep low-voltage electronics isolated from mains, in a proper enclosure.
- Never test with the motor connected until every item above has been verified.
- Do not leave the system unattended until fully validated.

## Software behaviour to understand

- Faults are latched and need a manual reset; reset is refused while a fault condition persists.
- Anyone on the hotspot can control the pump; the dashboard has no login. Use a strong hotspot password.
- A vibration sensor mounted on the pump may trigger during normal running.
