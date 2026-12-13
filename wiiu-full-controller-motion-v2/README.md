# Wii U Full Controller & Motion Test v2

This is a separate replacement for v1. It deliberately copies the known-working `wiiu-button-test` network method: UDP socket plus `sendto()`, with simple plain-text packets. It does not use JSON parsing or ACK matching.

It reads VPAD input continuously until HOME exit and reports button held/press/release masks, both analog sticks and stick-click buttons, accelerometer XYZ, gyro XYZ, angles, magnetometer XYZ, direction vectors, touch data, battery, volume, headphones and mic status.

The Black phone receiver writes a temporary `.txt.part` file in Android Download and renames it to `WiiU_Full_Controller_Report_YYYYMMDD-HHMMSS.txt` after an EXIT packet.

Phone IP: `10.197.195.254`; UDP port: `47650`.

1. Save `tools/termux/wiiu-full-controller-receiver-v2.py` in `/storage/emulated/0/Ringtones/`.
2. Stop any other receiver using UDP port 47650.
3. Run `cd /storage/emulated/0/Ringtones && python wiiu-full-controller-receiver-v2.py`.
4. Launch the v2 WUHB, test controls and motion, then exit with HOME.
5. Wait for REPORT FINALIZED, then open Android Download.

Do not install until the new GitHub Actions build succeeds.
