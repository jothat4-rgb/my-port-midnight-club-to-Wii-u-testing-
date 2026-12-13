# Wii U Compatibility Suite v1

A separate combined compatibility test. It does not modify the known-good cube, platform probes, or memory stress test.

## Tests included
- Conservative memory ladder through 4 MiB, eight simultaneous 256 KiB blocks, and 32 repeated allocation/free cycles.
- SD card mount and root-directory read using WUT FS APIs at `/vol/external01`.
- 12 seconds of Wii U GamePad VPAD sampling; press buttons and move both sticks during that window.
- A worker thread that performs a bounded 2,000-step task and is joined on completion.
- Audio service initialization check using AXInit/AXIsInit, followed by AXQuit. This checks audio subsystem startup/shutdown, **not audible sample playback**.
- Existing on-screen logs, OSReport, Termux UDP diagnostics, bounded ACK waits, heartbeat, and clean exit.

## Run
Start the existing Termux receiver:
```sh
cd /storage/emulated/0/Ringtones && python wiiu-diagnostic-receiver.py
``
Then launch `wiiu_compatibility_suite_v1.wuhb`.

During the 12-second controller stage, press buttons and move the left and right sticks. An SD card should be inserted for the SD mount test. The test only mounts and reads the root directory; it does not write or modify the card.

## Interpretation
Each stage reports independently. SD unavailable is a warning if no SD card is inserted. Audio is an initialization check only; actual sound playback needs a separate controlled tone/voice test. The memory ladder is capped and does not intentionally exhaust the heap.

This is a platform compatibility probe, not the game runtime. A pass does not prove that Xbox guest memory, original game assets, or the full game's audio/video systems are compatible.
