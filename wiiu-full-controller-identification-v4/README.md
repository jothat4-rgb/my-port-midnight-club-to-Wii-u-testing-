# Wii U Full Controller Identification Test V4

V4 is a separate test; it does not modify V3 or the known-good button-test baseline.

- Reports all documented VPAD button bits, including stick-direction emulation and repeat.
- Keeps raw hold, trigger and release masks. Any undocumented set bit is printed as UNKNOWN_BIT_n.
- Labels left/right analog stick X/Y values and positive/negative direction.
- Labels all six motion axes: accelerometer X/Y/Z and gyroscope X/Y/Z, with sign.
- Also reports integrated angles, magnetometer, direction vectors, touch inputs, battery, volume, headphone and microphone state.
- Uses plain-text UDP on phone 10.197.195.254 port 47650, report interval target 50 ms.
- HOME is not intercepted or disabled. The normal WHB process exit loop is preserved; press HOME to leave the app.

## Receiver setup

Save `tools/termux/wiiu-full-controller-identification-receiver-v4.py` in `/storage/emulated/0/Ringtones/`. Stop the previous receiver, then run:

```sh
cd /storage/emulated/0/Ringtones && python wiiu-full-controller-identification-receiver-v4.py
```

The report is saved in Android Download as `WiiU_All_Buttons_All_Axes_V4_YYYYMMDD-HHMMSS.txt`.
