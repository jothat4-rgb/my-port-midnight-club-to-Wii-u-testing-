# Wii U Port — Source and Dependency Inventory

Status: initial source inspection, 2026-12-12
Scope: repository source review only. No game code has been compiled for Wii U in this step.

## Summary

The repository already contains the full Midnight Club 3 recompilation project and its vendored xboxrecomp toolkit, alongside the separately tested Wii U GX2 diagnostic applications.

The existing game project is not a Wii U port. Its supported targets in the project documentation are Nintendo Switch, Linux, macOS, Windows, and Android. The Nintendo Switch target uses devkitA64/libnx and is not binary-compatible with Wii U. The Wii U needs a separate WUT/devkitPPC platform target and GX2 integration.

The most promising route is to reuse the existing XBE-to-C lift and as much of the game/runtime logic as can be made architecture-neutral, while implementing a Wii U host/platform backend. This is a substantial port, not a direct conversion of the Switch NRO or Xbox XBE.

## Confirmed repository facts

- The project README describes Xbox XBE code being lifted instruction-by-instruction to C by xboxrecomp.
- The project Makefile has a `lift` target that parses the XBE and generates C into `work-<game>/gen`; that generated directory is ignored/not committed.
- The project supports two game variants, DUB Edition and Remix. The active project configuration is `GAME=remix`, with Remix-specific settings under `config/remix/` and overrides in `src/games/remix/recomp_manual.c`.
- The root CMakeLists requires generated files (`recomp_funcs.h`) and XBE facts before the game executable can be built.
- The game entry point in `src/main.c` initializes Xbox memory, device/runtime subsystems, kernel services, dispatch, and then calls the lifted XBE entry point.
- The existing Switch host glue is `src/switch_nx.c`, compiled only for `NINTENDO_SWITCH`; it uses Switch/libnx-specific services.
- The existing Switch build script expects devkitA64/libnx and SDL2 from devkitPro. It produces an NRO, not a Wii U RPX/WUHB.
- The existing graphics/runtime stack includes Xbox D3D8 compatibility, NV2A register/pushbuffer handling, and an OpenGL renderer (`xboxrecomp/src/nv2a_gl`) or an optional Vulkan renderer (`xboxrecomp/src/nv2a_vk`).
- The existing input layer uses SDL2 on desktop and a Switch-specific `xinput_nx.c` backend when building for Nintendo Switch.
- Audio includes DirectSound compatibility, an MCPX APU implementation, and SDL/host output dependencies.
- Kernel/platform code includes memory mapping, file access, threading, synchronization, crypto, and host OS assumptions.
- The repository tree contains Wii U smoke, diagnostic, and cube test projects, but no existing Wii U game-runtime target or Wii U backend in the main game CMake configuration.
- No extracted Remix disc folder or `default.xbe` is tracked in the repository tree. The actual lift therefore cannot be reproduced in GitHub Actions from the repository contents alone; it requires the user's own extracted game files supplied to the build environment.

## Architecture map

| Area | Existing implementation | Wii U work required |
|---|---|---|
| Game code | Lifted Xbox instructions emitted as C | Verify generated C and helper ABI on PowerPC; address host assumptions and compiler issues |
| Entry/boot | `src/main.c` shared boot sequence | Add Wii U-specific boot, logging, failure path and clean shutdown |
| Host/platform | Win32 and POSIX platform primitives; Switch glue | Implement WUT/devkitPPC equivalents without pulling in libnx |
| Graphics | Xbox D3D8/NV2A pushbuffer execution, OpenGL or Vulkan renderer | Translate the NV2A/pushbuffer output to GX2 or provide an equivalent renderer; the cube test only proves basic GX2 drawing |
| Input | SDL2, Win32 XInput, Switch libnx mapping | Map Wii U GamePad, Pro Controller and supported Wii Remotes to the Xbox input model |
| Audio | DirectSound, MCPX APU and host audio output | Connect the mixer/APU output to Wii U audio services and validate latency/format |
| Filesystem | Host file APIs and Switch SD paths | Mount/read extracted disc content and saves using Wii U filesystem services |
| Memory | Xbox virtual memory layout, guest address translation and host mapping | Rework address-space/memory aliasing for Wii U; do not assume the Windows mapping design works on PPC |
| Threads/sync | Host thread and synchronization primitives | Adapt to WUT/POSIX-compatible Wii U threading and test scheduling/timing |
| Movies | Bink/native video path with FFmpeg dependencies | Determine required codecs and implement/test a feasible Wii U playback path |
| Diagnostics | Existing crash/trace/log infrastructure plus proven Wii U UDP receiver | Preserve guest-state traces and add Wii U stage logs, OSReport, UDP acknowledgements and local fallback logs |

## Critical technical risks to resolve before a game build

1. **Guest memory mapping.** The existing memory design is built around reproducing Xbox virtual addresses and aliases. The toolkit's memory-layout documentation specifically describes Windows mapping behavior and host assumptions. Wii U virtual address availability and cache/DMA constraints need a dedicated design and tests.
2. **Renderer replacement.** The current game runtime sends NV2A pushbuffer work to OpenGL/Vulkan renderers. The tested Wii U cube renderer is a small GX2 sample; it is not yet an NV2A or D3D8 compatibility renderer. A translation layer is a major subsystem.
3. **Host API boundaries.** The CMake project selects Win32, POSIX, Android, or Switch implementations. There is no Wii U branch today. Wii U-specific sources and compile definitions must be introduced carefully.
4. **PowerPC build semantics.** The lifted code must compile correctly for the Wii U's PowerPC target. We must audit generated-code helpers, inline assembly, atomics, TLS, floating-point behavior, alignment, and assumptions about pointer width/endianness before attempting a large build.
5. **Audio, input, filesystem and threading.** These are separate host services; the Switch implementations are useful references but not drop-in Wii U code.
6. **Game data availability.** The repository does not contain the extracted Remix disc. A build workflow must accept the user's own legally obtained/extracted files without committing or publishing them.

## Diagnostic requirements

The Wii U game target must retain:
- a unique build ID and version in every log;
- boot-stage begin/success/failure messages;
- exact subsystem and function labels, error values and source locations where available;
- guest CPU register state, guest stack and recent indirect-call trace on recoverable crashes;
- Wii U OSReport output;
- non-blocking, time-bounded UDP reports to the Black phone's Termux receiver at the established address/port;
- a local log fallback if the receiver is unavailable;
- shutdown/exit stage reporting, including time spent returning to the Wii U Menu.

The receiver is optional for game execution: network failure must never prevent the game from launching or exiting. Diagnostics must not create a new freeze.

## Safe implementation sequence

1. Keep `wiiu-cube-netdiag-v1/`, the color smoke test, and the network diagnostic test untouched.
2. Add a new Wii U runtime-shell project in a separate folder and workflow. It should test WUT startup, log output, UDP diagnostics, and clean return to the Wii U Menu without game code.
3. Audit and isolate the platform APIs used by the game runtime. Add compile-time Wii U selection without changing existing Switch/desktop behavior.
4. Prove PowerPC compatibility with small runtime/library tests before compiling all generated game code.
5. Implement and test Wii U memory and file access.
6. Implement the renderer path, starting with the smallest NV2A/pushbuffer features the game actually uses.
7. Add input and audio backends, then movies if required.
8. Only then attempt to link and boot the full lifted Remix game code. Keep every failed stage diagnosable.

## Current conclusion

The next code change should not be an attempted full game build. The next safe engineering deliverable is a versioned Wii U runtime shell that reuses the already proven WUT/GX2/UDP diagnostic patterns, then a platform-compatibility audit. This avoids producing a misleading WUHB that merely launches a test screen while none of the game runtime is present.
