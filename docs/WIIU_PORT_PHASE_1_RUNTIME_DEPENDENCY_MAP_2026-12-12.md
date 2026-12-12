# Wii U Port — Runtime Dependency Map (2026-12-12)

This document records the first source-level dependency pass against the vendored xboxrecomp runtime. It is a planning/audit artifact, not a claim that these libraries already compile for Wii U.

## Current CMake dependency map

| Runtime area | Current implementation | Wii U implication |
|---|---|---|
| Platform primitives | `xboxrecomp/src/platform/win32_compat.c`, pthreads on POSIX | Needs a WUT/libogc-compatible implementation of the required host primitives, not the POSIX source as-is. |
| Xbox kernel | `src/kernel` static library; depends on `platform`; memory, file, thread, sync, HAL, bridge | Core Xbox semantics are candidates to preserve, but host calls and guest memory assumptions need auditing. |
| D3D8 | Windows D3D11; desktop GL; null layer on Switch/Android | Switch's null D3D8 layer is not a Wii U renderer. The active game path uses NV2A push-buffer execution, so the complete graphics chain still needs a Wii U backend. |
| NV2A | `nv2a_core.c`, D3D11-oriented PGRAPH file, push-buffer replay | Register/device logic may be reusable; platform hooks and the rendering executor need inspection and likely replacement/adaptation. |
| Renderer | OpenGL or Vulkan under SDL host | Neither desktop GL nor Switch Vulkan/NVK is the Wii U GX2 path. |
| APU/audio | MCPX APU + DirectSound mixer; SDL2 audio for non-native-Windows builds, XAudio2 on native Windows | Preserve Xbox voice/mix semantics where possible; replace output device and callback/buffer scheduling. |
| Input | XInput device + SDL keyboard/touch; Switch adds `xinput_nx.c` | Add a separate Wii U input source mapping GamePad and supported controllers to Xbox pad state. |
| USB | OHCI emulation + Xbox USB gamepad | Avoid assuming Wii U USB hardware equals Xbox OHCI; first determine which game input path is actually used. |
| Video | FMV player and frame pump; FFmpeg optional in top-level project | Bink files exist in the user's local extracted folder. Decoder/output path requires a Wii U-specific decision and graceful fallback. |
| Application host | `src/main.c`; Switch adds `src/switch_nx.c`, Android/Windows their own host files | Add a separate Wii U host file and startup path; do not reuse libnx. |

## High-risk areas to resolve before linking the full game

### 1. Guest memory and address translation

The main boot path initializes the Xbox memory layout and the guest stack before dispatching the lifted XBE entry point. This is not equivalent to allocating one ordinary buffer. The Wii U process address space, alignment, cache behavior and 32-bit pointer model must be checked against the Xbox guest memory map. Any 64-bit assumptions in the runtime must be found before attempting a PowerPC build.

### 2. Threading and synchronization

The POSIX platform library currently relies on pthreads. Wii U needs an explicit mapping to supported WUT/OS thread and synchronization primitives. Priority, stack size, suspend/resume, events and condition-variable semantics must be checked; simple name substitution is not sufficient.

### 3. Graphics is the largest porting task

The current runtime's NV2A push-buffer execution and renderer are designed around desktop OpenGL/Vulkan or Windows D3D11. The cube test validates GX2 can render a small independent scene, but it does not translate the Xbox GPU command stream. The first graphics milestone is a separate GX2 renderer probe with persistent frame presentation and diagnostics; then the guest NV2A state/shader/resource mapping can be designed.

### 4. Storage and assets

The game expects an extracted disc directory containing `default.xbe` and the game data. The user's report shows the extracted Remix folder contains 908 files, including 106 BIK videos and large Xbox-specific asset containers (`.xbck`, `.xbpf`, `.xwb`, `.xsb`, `.xpr`). The Wii U filesystem adapter must support the game's actual path and file-access patterns. Do not assume the asset formats are directly loadable by GX2.

## First implementation sequence

1. Add a standalone WUT platform compile probe in a new versioned directory. It must not touch the cube baseline.
2. Confirm exact available WUT APIs/toolchain flags for thread, mutex, condition/event, time, filesystem, GX2 and audio.
3. Implement a minimal Wii U host/platform layer with stage logging and a local SD log. Keep UDP reporting optional and bounded so network failure cannot block startup or exit.
4. Build focused compile probes for each host service before integrating them into xboxrecomp.
5. Add a Wii U CMake/toolchain target that excludes SDL, desktop GL, Vulkan/NVK, Win32, libnx and unsupported POSIX dependencies.
6. Only after the runtime libraries compile, connect the locally generated Remix lift and game folder.

## Do not do yet

- Do not try to upload or commit the 4.5 GB game folder.
- Do not compile the entire generated lift against Wii U before the runtime layer is ready.
- Do not replace the working cube test with a game renderer experiment.
- Do not claim that the cube test establishes full 3D game graphics compatibility.
