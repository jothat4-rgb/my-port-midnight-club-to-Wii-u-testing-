# Wii U Full Controller & Motion Test v1

Unlimited-duration GamePad capture. It does not alter known-good tests.

Captures all VPAD button masks (held, press and release), including A/B/X/Y, D-pad, L/R/ZL/ZR, +/-/HOME/SYNC/TV and L3/R3 stick clicks; both sticks; accelerometer XYZ; gyroscope XYZ; integrated angles; magnetometer XYZ; direction basis; raw and filtered touch; battery, volume, headphone and microphone status.

Button processing is set to TIGHT and each read drains up to 16 queued VPAD samples. The app samples continuously until HOME exit and streams about 10 report samples per second to the Black phone.

The phone receiver writes a temporary .txt.part under /storage/emulated/0/Download and renames it to WiiU_Full_Controller_Report_YYYYMMDD-HHMMSS.txt after receiving the exit packet. If interrupted, the partial report remains.

Setup:
1. If Termux shared-storage permission is not already enabled, run termux-setup-storage and approve.
2. Download tools/termux/wiiu-full-controller-receiver.py into /storage/emulated/0/Ringtones/.
3. Stop the old diagnostic receiver (Ctrl+C).
4. Run: cd /storage/emulated/0/Ringtones && python wiiu-full-controller-receiver.py
5. Launch the WUHB, test all buttons/sticks/motion/touch, then exit with HOME.
6. Wait for REPORT FINALIZED and open Android Download.

Receiver uses UDP port 47650 and phone IP 10.197.195.254. The report is saved on the phone, not Wii U SD.
