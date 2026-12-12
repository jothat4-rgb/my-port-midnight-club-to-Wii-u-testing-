# Wii U Port — Phase 1 Source Audit (2026-12-12)

Status: source inspection completed; no game-runtime files or known-good Wii U tests changed.

## Confirmed starting point

The project is a static recompilation of the Xbox executable. The Remix selection is already explicit in the source tree:

- `config/remix/game.env` identifies the title as Midnight Club 3: DUB Edition Remix and sets the Remix disc prefix.
- `config/remix/game.h` contains Remix-specific guest addresses and runtime defaults.
- `src/games/remix/recomp_manual.c` is the Remix-specific manual override file.
- `src/main.c` is the shared boot path and calls the generated `xbe_entry_point()` after memory/runtime initialization.
- The generated lifted C is deliberately not tracked. CMake requires `work-remix/gen/recomp_funcs.h` and `config/remix/xbe_facts.h`, both produced by the local lift process from the extracted retail disc.

The user's extracted Remix folder remains local on the Black phone. The 7.28 GB ISO and 4.5 GB extracted folder have not been uploaded to this repository.

## Why the existing targets cannot be reused as a Wii U build

The upstream top-level CMake project currently selects desktop, Android, or Switch host code. The Switch target adds `src/switch_nx.c` and uses devkitA64/libnx. Its renderer options are OpenGL or Vulkan. None of these is a Wii U target.

The vendored `xboxrecomp/CMakeLists.txt` builds the common runtime in separate libraries:

- platform primitives
- Xbox kernel replacement
- D3D8 compatibility
- DirectSound/audio
- MCPX APU
- NV2A GPU and push-buffer executor
- USB/input
- video
- desktop OpenGL or Vulkan renderer when the SDL host is selected

The current graphics path is not a small wrapper around GX2: the existing renderers execute the Xbox NV2A/D3D8 command stream through OpenGL or Vulkan. A Wii U backend must preserve that Xbox rendering behavior or implement a carefully scoped compatibility layer; simply linking the cube test does not render the game.

## Porting boundaries

A Wii U implementation needs distinct replacements/adapters for:

1. Build target and startup: devkitPPC/WUT, RPX/WUHB packaging, entry point and lifecycle.
2. Host platform primitives: threads, synchronization, timing, filesystem, environment/settings and logging.
3. Guest memory: preserve the Xbox guest address/memory model and validate alignment, address translation and allocation assumptions on 32-bit PowerPC.
4. Graphics: replace the desktop GL/Vulkan presentation/backend with GX2 while retaining the NV2A/D3D8 guest-facing semantics.
5. Input: map Wii U GamePad, Wii U Pro Controller and supported controllers into the Xbox pad state expected by the game.
6. Audio: adapt the existing software mixer/APU output to Wii U audio facilities, with bounded buffering and diagnostics.
7. Video: assess Bink playback and the 106 local BIK assets; movie playback must not block the game if the decoder/backend is unavailable.
8. Storage: mount the extracted game data and save directory through Wii U filesystem APIs; never expect the Xbox ISO itself at runtime.
9. Diagnostics: retain stage-tagged logging, crash context where possible, bounded network reporting to the phone, and a local log fallback.

## Immediate engineering order

Do not attempt to compile all lifted game code for Wii U yet. The target cannot link until the runtime dependencies above are resolved.

1. Keep `wiiu-cube-netdiag-v1/` and all earlier smoke tests immutable.
2. Create a new Wii U runtime platform directory and a minimal WUT compile/link probe, separate from the cube baseline.
3. Add and test platform services one at a time: lifecycle/logging, time, filesystem, threads/synchronization, input, audio.
4. Audit the existing runtime source for POSIX/Win32/SDL/OpenGL/Vulkan assumptions and classify each dependency as reusable, replaceable or blocking.
5. Establish a GX2 rendering backend that can draw a known test scene continuously before connecting the game's NV2A command stream.
6. Only then connect the Remix generated code and local game data, retaining the diagnostic receiver throughout.

## Current hard blockers / facts not to assume

- The generated Remix C lift and `xbe_facts.h` are local build outputs and are not present in the GitHub source tree.
- The assistant cannot read the 4.5 GB folder directly from the phone. The user's local report establishes file counts, extensions and XBE signatures, but does not prove that the lift has completed.
- The working cube test proves a basic WUHB launch, GX2 rendering and phone↔Wii U UDP diagnostics. It does not prove the complete game renderer, memory layout, audio, input or game runtime.
- The approximate 89% reliability goal is a target, not a measured result.

## Safety rules

- Do not edit or overwrite `wiiu-cube-netdiag-v1/`, `wiiu-diagnostic-test-v1/`, or the original smoke test.
- Every new hardware experiment gets a new versioned directory and workflow.
- Keep the phone diagnostic receiver protocol at UDP port 47650 unless a separately versioned test explicitly changes it.
- Do not claim a game build or successful game boot until the lifted code is actually compiled, linked, packaged and tested on the Wii U.
