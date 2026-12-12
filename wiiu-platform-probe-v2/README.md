# Wii U Platform Probe v2

This is a new isolated test. It does not modify the known-good cube/network baseline or Platform Probe v1.

## What it tests

- The same WUT startup, on-screen logging, clock/sleep, mutex, bundled-content read, heartbeat and clean-exit checks that passed in v1.
- UDP diagnostics sent to the Black phone at `10.197.195.254:47650`.
- Termux acknowledgement for each message, including startup, clock, mutex, content file, ready, heartbeat and shutdown.
- A maximum of two attempts per message, each with a 350 ms ACK wait. The socket is nonblocking while waiting. A missing phone/ACK cannot cause an indefinite wait.

## Before running on the Wii U

1. Connect the Wii U and Black phone to the White phone hotspot, as in the previous successful network test.
2. On the Black phone, start the existing receiver from Termux:
   ```sh
   cd /storage/emulated/0/Ringtones && python wiiu-diagnostic-receiver.py
   ```
3. Leave Termux open and listening on UDP port 47650.
4. Install and launch the v2 WUHB.

The phone address is currently the previously tested Black phone address, `10.197.195.254`. If that address changes, this test will need its destination updated.

## What success looks like

Termux should print messages with source `wiiu-platform-probe-v2/source/main.c`, from the Wii U. The on-screen console should show the phone ACK count increasing. The receiver writes a timestamped JSONL log in the current Termux folder.

If the receiver is not running or the network is unavailable, the probe reports ACK timeouts locally and continues. Each message has a bounded wait; there is no indefinite network wait.

## Scope limits

This is still a platform/API probe, not the Midnight Club 3 game runtime. It does not execute lifted Xbox code or test Xbox memory, NV2A graphics, game audio, controller mapping, BIK video playback or the actual game assets. The known-good cube and earlier network test remain untouched.
