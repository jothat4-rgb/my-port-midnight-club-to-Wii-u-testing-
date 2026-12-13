# Wii U memory audit — phase 2: kernel, GPU command streams, and API boundaries

Status: source inspection only. No production files changed.

This continues `KERNEL_MEMORY_AUDIT.md`. It broadens the scan into kernel helper files, GPU pushbuffer processing, audio, and Direct3D resource code.

## Additional confirmed guest-memory paths

### GPU pushbuffer scanner

File: `xboxrecomp/src/kernel/nv2a_pb_scan.c`

- Reads pushbuffer command words using direct `uint32_t` pointer dereferences from the Xbox physical-memory view.
- Writes the DMA GET register through a volatile 32-bit pointer.
- The command words are Xbox-produced little-endian values. A big-endian PowerPC CPU must decode them explicitly as little-endian.
- The DMA GET pointer is a device/register access and must retain its hardware semantics; it must not be treated as ordinary RAM.

This is a separate high-priority path: the generated game-code accessors alone do not fix GPU command parsing.

### GPU pushbuffer replay helper

File: `xboxrecomp/src/nv2a/nv2a_pb_replay.c`

- Defines `RMEM32(addr)` as a direct volatile 32-bit dereference through `g_xbox_mem_offset`.
- This is another guest-memory access path and must use the shared little-endian guest accessor when it reads Xbox RAM.
- The static menu pushbuffer data arrays are host-compiled data, not guest memory; they should not be byte-swapped as if they were Xbox RAM.

### Kernel runtime library

File: `xboxrecomp/src/kernel/kernel_rtl.c`

- `xbox_RtlCompareMemoryUlong` reads a caller-provided buffer as `ULONG` words. The pointer may be a guest buffer supplied through the kernel bridge, so the bridge's pointer ownership and endian boundary must be made explicit.
- The guest backtrace helper reads stack words directly from the Xbox stack mapping. Those values are Xbox little-endian return addresses and need endian-aware reads.
- Other inspected string routines operate on byte strings or structures passed by the bridge. They require a pointer-origin audit rather than a global byte swap.

### Kernel HAL

File: `xboxrecomp/src/kernel/kernel_hal.c`

- `irql_publish` writes a single byte into the guest TIB. Byte order is not an issue for this byte access.
- The TIB is still guest memory, so it should eventually share the guest-memory validation/synchronization boundary if strict mode is enabled.

## Paths that appear host-owned or need pointer-origin confirmation

### Kernel memory and file/I/O helpers

Files inspected:
- `kernel_memory.c`
- `kernel_file.c`
- `kernel_io.c`
- `kernel_ob.c`
- `kernel_pool.c`
- `kernel_rtl.c`
- `kernel_sync.c`
- `kernel_thread.c`
- `kernel_crypto.c`
- `kernel_hal.c`

Most `memcpy`/`memset` occurrences in these files operate on host-owned temporary structures, host allocations, file buffers, or byte strings. They are not automatically bugs and must not be globally replaced.

However, several functions accept pointers that may originate from guest arguments. Before the Wii U port uses these APIs, the bridge must establish whether each pointer is:
1. a guest virtual address,
2. a host pointer into the guest mapping, or
3. a host-owned allocation.

Only the first two belong to guest-memory access policy. A host pointer into guest RAM must not be mistaken for an ordinary host allocation.

### DirectSound and D3D resource paths

Files inspected:
- `audio/dsound_device.c`
- `d3d/d3d8_resources.c`
- `d3d/d3d8_device.c`
- `d3d/d3d8_shaders.c`
- `d3d/d3d8_states.c`

The sampled copies and fills mostly manipulate host audio buffers, GPU upload buffers, shader constants, and host-side state. These are not proven Xbox guest-memory accesses. D3D vertex/index/resource data can originate from guest memory at API boundaries, so those input-copy paths still need tracing from the bridge/API caller to the backing pointer before being classified.

### NV2A pushbuffer executor

File: `kernel/nv2a_pb_exec.c`

Most inspected `memcpy`/`memset` calls are internal host-side GPU state, shader, vertex, or image buffers. Some routines consume data copied from the pushbuffer, so their input must be decoded correctly at the scanner boundary. Avoid blanket-swapping internal GPU state arrays.

## Updated priority order

1. Generated game-code memory operations and all hidden lifter shortcuts.
2. Central guest-memory access and MMIO fallback in `xbox_memory_layout.c`.
3. Kernel bridge lvalue macros and pointer-taking call sites.
4. GPU pushbuffer command-word reads and replay `RMEM32`.
5. Guest stack/backtrace and guest-buffer helpers in kernel runtime code.
6. Trace guest-origin pointers through D3D/audio APIs before deciding whether a copy is host-only or guest-backed.
7. Keep device registers, host-owned allocations, and static host data outside ordinary guest-RAM byte swapping.

## Scope and limitations

This is a targeted source scan, not a complete proof of all memory access paths. It does not yet trace every guest buffer through every API, audit every graphics/audio backend, or execute any code on Wii U hardware. No production source files were modified.
