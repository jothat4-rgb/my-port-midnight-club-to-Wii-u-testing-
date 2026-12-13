# Wii U Memory Stress Test v1

A new, isolated hardware test. It does not edit or replace Memory Probe v1, Platform Probe v1/v2, or the known-good cube/network baseline.

## What it tests
- Single-allocation ladder: 64 KiB, 128 KiB, 256 KiB, 512 KiB, 1 MiB, 2 MiB, then at most 4 MiB.
- Stops the ladder at the first unavailable allocation and reports the reached limit; it does not intentionally exhaust the heap.
- Eight simultaneous 256 KiB allocations (up to 2 MiB total), with alignment and full write/read verification.
- 32 repeated 64 KiB allocate/verify/free cycles.
- Releases all successful allocations, including partial multi-block runs.
- Reports stages to the TV/GamePad log and to the existing Black phone Termux receiver over bounded UDP ACK attempts.

## Run
Start the existing Termux receiver with:
cd /storage/emulated/0/Ringtones && python wiiu-diagnostic-receiver.py

Then launch wiiu_memory_stress_v1.wuhb on the Wii U.

## Interpret results
ladder_step reports each successful single allocation. ladder_limit means the next size was unavailable, not necessarily that the entire test failed. multi_block and repeat_cycles report their own results. summary records the largest single verified block and the other test outcomes.

## Safety and limits
The largest single request is capped at 4 MiB. The simultaneous test is capped at 2 MiB total. Repeated cycles are 64 KiB each. The test never loops indefinitely trying allocations and always frees blocks it successfully allocated.

This tests ordinary WUT default-heap behavior only. It does not establish the total free heap, reproduce Xbox memory regions or virtual address layout, or prove the original Xbox game's memory manager can run unchanged. A pass is useful compatibility evidence, not proof of game compatibility.
