# Midnight Club 3: DUB Edition Remix — Wii U Port Roadmap

Status date: 2026-12-12

## Purpose

This document records the first source-code assessment and the staged plan for bringing the original Xbox version of Midnight Club 3: DUB Edition Remix to the Wii U. It is a plan, not a claim that the game has already been ported.

## Non-negotiable development rule: keep diagnostics

The Wii U diagnostic system stays enabled throughout development and hardware testing. Do not remove it merely to make a build smaller or quieter.

Every major subsystem should report:
- initialization start and result;
- the exact stage/function that failed;
- error code and useful source location when available;
- important resource creation and destruction;
- runtime warnings and recoverable errors;
- shutdown and return-to-menu stages.

Use the existing UDP reporting to the Black phone's Termux receiver when available, plus local Wii U OSReport output. Network diagnostics must be non-blocking or time-bounded so a missing phone/receiver cannot stall the game. Where practical, also retain a local log so diagnostics survive a Wi-Fi failure. Diagnostic failures must not be misreported as game failures.

Keep a known-good test untouched. New experiments go into new versioned folders and workflows. Do not overwrite `wiiu-cube-netdiag-v1/`, the earlier color smoke test, or the network diagnostic test.

## What has been established

- A WUT/devkitPPC GitHub Actions build has produced installable Wii U WUHB test applications.
- The separate color test launched on the Wii U.
- The combined cube/network diagnostic test loaded an embedded GX2 shader, created its position and colour buffers, and issued draw calls for TV and GamePad.
- The user has now reported that the cube moved and appeared on both screens. The shared photograph confirms a clearly visible multicolour 3D object on the GamePad.
- Wii U-to-phone UDP diagnostics and acknowledgements have worked over the two-phone hotspot arrangement.
- These results prove useful pieces of the Wii U homebrew graphics and diagnostic foundation. They do not yet prove that the original game code or its runtime can execute on Wii U.

## Source-project assessment

The upstream project is `laureladastra/mcdub3-nx`. Its README describes the original Xbox game as lifted instruction-by-instruction to C using xboxrecomp, with a reported lift of 21,585 functions and approximately 2.98 million lines of generated C. The same README identifies an OpenGL renderer and platform support for Nintendo Switch, Linux, macOS, and experimental Windows; it does not list Wii U support.

The upstream Makefile confirms the broad pipeline:
1. `make lift` parses the XBE and generates lifted C under `work-<game>/gen`;
2. `make build` builds the desktop/OpenGL target;
3. `make switch` builds the Switch NRO using its own build scripts/container.

The existing Switch port is a useful reference for platform integration, but its renderer and Switch-specific APIs cannot simply be copied into a Wii U build. The Wii U uses PowerPC hardware and GX2/WUT, so we must identify and replace platform-specific dependencies rather than assume that the Switch binary or OpenGL backend is portable.

## Port strategy

### Phase 1 — map the code and dependencies

Before attempting a full compile, identify:
- the lifted game-code output and how it is generated from the user's own extracted Remix disc;
- xboxrecomp runtime code that is architecture-specific or assumes an x86 host;
- the existing Switch platform layer and which parts are Switch-only;
- the graphics API boundary and all OpenGL calls/resources/shaders;
- audio, input, filesystem, threading, timing, memory, movie playback, and controller vibration dependencies;
- build-time generated files and external libraries.

Deliverable: a dependency inventory separating reusable game logic from code that must be adapted for Wii U.

### Phase 2 — make a Wii U runtime shell

Create a new versioned Wii U project, separate from the cube baseline. It should:
- initialize WUT, GX2, audio, input, storage, timing, and diagnostics in independently testable stages;
- report each stage to Termux and OSReport;
- show a useful on-screen failure state if initialization stops;
- shut down cleanly and return to the Wii U Menu;
- remain usable if the phone receiver is absent.

The existing cube test remains the graphics reference, not the game renderer.

### Phase 3 — bring up the recomp runtime in small pieces

Compile and link the smallest architecture-compatible pieces first. Resolve unsupported host assumptions and compiler/runtime issues in isolation. Do not try to compile all generated game code until the required runtime and dependencies are understood.

Use small test targets and exact build logs. Preserve the first failing compiler/linker error rather than masking it with broad changes.

### Phase 4 — replace platform services

Implement Wii U equivalents behind clear interfaces for:
- graphics (GX2);
- input (Wii U GamePad, Wii U Pro Controller, Wii Remote where supported);
- audio;
- filesystem and disc assets;
- clocks, timers, and threads;
- memory/resource management;
- movie/video playback if required by the game;
- save data and configuration.

Keep the game logic as unchanged as practical; isolate Wii U-specific behavior in the platform layer.

### Phase 5 — staged game bring-up

Use a progression such as:
1. runtime starts and reports a clean shutdown;
2. game initialization reaches known checkpoints;
3. file system opens required game data;
4. renderer displays a basic game frame;
5. menus and input work;
6. audio and movies work;
7. player/car/world systems initialize;
8. driving and races are playable;
9. saves, longer sessions, and edge cases are verified.

At every stage, keep the diagnostic trace and record exact results on real Wii U hardware.

## Reliability target and release criteria

The user's stated goal is roughly 89% reliability, or practical stability where remaining issues are minor enough that most players would not be bothered by them. This is a target, not a measured current reliability percentage.

Do not declare the target achieved based on a successful launch or one play session. Track repeatable tests such as:
- successful launches and clean exits across repeated attempts;
- crashes, hangs, and recoverable errors;
- stability over extended play sessions;
- performance consistency and frame pacing;
- input, audio, graphics, storage, and save correctness;
- behavior after returning to menus and restarting;
- diagnostics completeness when a failure occurs.

Keep a full diagnostic development build until these tests pass consistently. A later release build may reduce routine logging only if a diagnostic build/configuration remains available and the release has been independently tested.

## Immediate next engineering task

Complete Phase 1: build a source/dependency inventory from the upstream project and the Wii U test repository. Do not modify the known-good cube baseline. Do not claim a game build exists until the original recomp runtime and game code have actually been compiled and launched on Wii U.
