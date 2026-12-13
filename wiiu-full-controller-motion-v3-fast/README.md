# Wii U Full Controller & Motion Test v3 Fast

Separate faster-reporting test. The original v2 and the original button-test repository remain unchanged.

- Wii U keeps polling VPAD input in the main loop (approximately every 4 ms).
- Phone report target is every 50 ms (20 reports per second), which is five times as frequent as v2's 100 ms reporting.
- The phone receiver flushes each sample to disk immediately; its console progress message appears every 10 samples.
- Captures buttons, both analog sticks, accelerometer, gyro, angles, magnetometer, direction vectors, touch data and controller status.
- Phone IP: `10.197.195.254`; UDP port: `47650`.

## Phone setup

Save `tools/termux/wiiu-full-controller-receiver-v3-fast.py` in `/storage/emulated/0/Ringtones/`. Stop the old receiver first, then run:

```sh
cd /storage/emulated/0/Ringtones && python wiiu-full-controller-receiver-v3-fast.py
```

The completed report is saved in Android Download with the name `WiiU_Full_Controller_Fast_Report_YYYYMMDD-HHMMSS.txt`.

This is a faster reporting interval, not a guarantee that every tiny physical movement will be captured: the Wii U samples the controller continuously in its loop, and the phone receives snapshots at 50 ms intervals. The report is diagnostic, not a high-speed oscilloscope trace.
