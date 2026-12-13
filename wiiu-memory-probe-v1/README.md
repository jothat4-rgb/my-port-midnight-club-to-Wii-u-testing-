# Wii U Memory Probe v1

A separate hardware test. It does not modify Platform Probe v1/v2 or the known-good cube/network test.

## Tests
- Uses WUT's default-heap allocation API (MEMAllocFromDefaultHeapEx).
- Allocates blocks of 256 B, 4 KiB, 16 KiB and 64 KiB.
- Requests alignments of 4, 64, 256 and 4096 bytes and verifies the returned address.
- Writes a deterministic byte pattern, reads every byte back, and checks for corruption.
- Frees each successful allocation with MEMFreeToDefaultHeap.
- Sends stage results and bounded UDP acknowledgements to the Black phone at 10.197.195.254:47650.
- Continues locally if the phone is unavailable; each diagnostic has at most two 350 ms acknowledgement windows.

## Run
Start the existing Termux receiver:
`cd /storage/emulated/0/Ringtones && python wiiu-diagnostic-receiver.py`
Then launch the WUHB. Look for allocation, alignment, verify, cleanup and summary stages.

## Limits
This validates ordinary Wii U default-heap allocation, alignment, read/write integrity and cleanup for these test sizes. It does not yet emulate Xbox memory regions, virtual address layout, guest pointers, page protections, or the Xbox kernel memory manager. A passing result is a foundation, not proof that the full game's memory model is compatible.
