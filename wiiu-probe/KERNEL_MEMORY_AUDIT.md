# Wii U guest-memory audit: kernel and device paths

Status: investigation only. No production runtime or kernel source was changed.

This audit follows the PowerPC feasibility probes and the lifter/MMIO review. It records additional memory paths outside generated game functions that must be considered before enabling a Wii U big-endian build.

## Findings

### 1. Kernel bridge has its own raw guest-memory access layer

File: `xboxrecomp/src/kernel/kernel_bridge.c`

- `BRIDGE_MEM8`, `BRIDGE_MEM16`, and `BRIDGE_MEM32` directly dereference the host pointer formed from an Xbox VA plus `g_xbox_mem_offset`.
- These macros are used throughout kernel-data initialization, stack argument reads, launch-data structures, VM query output, and other bridge routines.
- On a big-endian PowerPC host, the 16- and 32-bit forms do not automatically preserve Xbox little-endian values.
- Some bridge routines also convert guest VAs to native pointers and pass them to host APIs. Examples include guest buffers, structure fields, and zero-fill/copy operations.

Important implementation constraint: replacing a `BRIDGE_MEM32` lvalue with a function call is not source-compatible at call sites that take its address (for example, passing `&BRIDGE_MEM32(...)` as a `PULONG`). Those cases need explicit temporary values and copy-back, or a carefully designed pointer-compatible boundary. Do not perform a blind macro substitution.

### 2. Central MMIO fallback mixes device routing and raw guest RAM

File: `xboxrecomp/src/kernel/xbox_memory_layout.c`

- `xbox_mmio_read` and `xbox_mmio_write` first dispatch registered device ranges to device callbacks.
- If no device handler matches, they directly dereference the guest-memory mapping using volatile 8/16/32-bit pointers.
- The fallback therefore needs endian-correct guest-memory access, while registered device callbacks must retain their device-specific width and ordering semantics.
- The function currently has no 64-bit MMIO operation in this interface.

This is a high-priority boundary for the future accessor design: preserve the device callback path, replace only the ordinary guest-RAM fallback, and do not split a device transaction into smaller operations without an explicit device rule.

### 3. Device and timing helpers also read/write guest-backed words directly

File: `xboxrecomp/src/kernel/xbox_memory_layout.c`

Examples found in counter mirrors, frame counters, fence mirrors, tick-count updates, and thunk-table scanning. These paths form host pointers from guest VAs and use volatile 32-bit loads/stores.

They need classification one by one:
- Guest-RAM fields should use the shared guest-memory access layer.
- Actual mapped device-register pointers must remain device/register accesses with the correct hardware semantics.
- A device pointer stored inside guest RAM must first be read as an Xbox little-endian value, then validated, before accessing the device mapping.

Do not convert every volatile pointer in this file indiscriminately; some are genuine device-register accesses.

### 4. Guest virtual-memory page initialization uses raw byte fills

File: `xboxrecomp/src/kernel/guest_vmem.c`

The page-commit path uses `memset` on guest backing memory to zero newly committed pages. Zero-fill is byte-order neutral for ordinary RAM, but the path still bypasses any future strict shared-lock/accessor policy. Its correctness depends on only touching ordinary RAM and on synchronization with guest execution.

### 5. NV2A and APU hooks mostly dispatch through device models

Files:
- `xboxrecomp/src/nv2a/nv2a_mmio_hook.c`
- `xboxrecomp/src/apu/apu_mmio_hook.c`

The inspected instruction handlers route reads/writes to NV2A/APU device-model functions with an explicit access size. These device transactions should not be rewritten as ordinary guest-memory byte accessors. Their decoder also reads host instruction bytes and updates a host CPU context; those are not Xbox guest-memory accesses.

The device models themselves still need a separate audit for guest-backed buffers and register storage, but the hook entry points are not a blanket target for scalar guest-memory conversion.

### 6. Other memory operations require context, not a global replacement

- `kernel_memory.c` contains host-side zeroing/copying of kernel buffers and structures; each pointer's ownership must be checked before changing it.
- `kernel_bridge.c` uses `memcpy`/`memset` for guest buffers and for host-owned data. Some byte copies are endian-neutral but can still bypass MMIO routing or strict synchronization.
- The runtime `xbox_memory.h` primarily describes mapping and loading; its presence in the scan is not evidence that each copy operation is a runtime guest access.

## Safe implementation implications

1. Keep the generated-code accessor conversion separate from kernel bridge conversion.
2. Introduce a shared, platform-neutral guest-memory API with clear address validation, little-endian behavior, and one coherent synchronization policy.
3. Keep device MMIO dispatch distinct from ordinary RAM access. Device callbacks preserve transaction width and ordering.
4. Audit every pointer-taking bridge call before changing lvalue macros. Use temporary values and copy-back where necessary.
5. Treat bulk copy/fill operations separately: define overlap behavior, direction-flag behavior for REP operations, MMIO policy, and synchronization with guest execution.
6. Keep real hardware register pointers and host-owned buffers out of the Xbox guest-RAM accessor layer.

## Scope and limitations

This was a targeted source review of the kernel bridge, guest VM, kernel memory, central memory layout, NV2A/APU MMIO hook files, and runtime memory header. It is not yet an exhaustive audit of every kernel, graphics, audio, or device-model source file. No production files were modified, and no Wii U hardware execution was performed.
