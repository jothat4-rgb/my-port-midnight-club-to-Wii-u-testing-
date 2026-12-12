# Wii U Port — Debugging and Build Policy

**Project rule: KEEP DEBUGGING ENABLED until the complete game build is finished and verified.**

This policy applies to the Wii U port work, including graphics tests, engine work, and later game integration.

## 1. Preserve known-good versions

- The hardware-tested `wiiu-cube-netdiag-v1` project is a protected reference implementation.
- Do not edit, replace, rename, or delete its source, Makefile, workflow, or content files for experiments.
- Make a new version/folder for every meaningful experiment.
- Keep earlier known-good colour, cube, and network tests available.

## 2. Keep diagnostics in every development build

Until the project is declared complete, retain:
- Stage-by-stage diagnostic messages.
- Error codes and source/stage labels where available.
- Network reporting to the Black phone's Termux receiver when available.
- Local `OSReport` output.
- A clear on-screen failure/status indication.
- Checks for shader loading, graphics resource creation, buffer locks, and other relevant initialization steps.
- Safe failure handling that avoids continuing into dependent operations after a detected failure.

Do not remove diagnostics merely because a test passed once. Do not claim a detected error can always be recovered from: a true GPU hang or system crash may still prevent reporting or normal exit.

## 3. Record every test

For each new test, record:
- Version/folder and exact source files changed.
- GitHub Actions run and artifact name.
- What was changed from the previous known-good version.
- Termux diagnostic output and any error codes.
- What appeared on the TV and GamePad.
- Whether controls, sound, storage, and other tested features behaved as expected.
- Any uncertain observations separately from confirmed facts.

If a popup or message appears during upload/installation, record video or a screenshot and preserve its exact wording. Do not infer its meaning until inspected.

## 4. Change one major variable at a time

Use the protected working renderer as the reference. In a new version, change one major feature or technical assumption at a time where practical. This makes regressions easier to identify and makes successful fixes reproducible.

## 5. Planned development sequence

1. Preserve the known-good cube renderer and diagnostic receiver.
2. Create a separate next-version graphics test copied from the known-good renderer.
3. Verify continuous rendering and confirm output on both TV and GamePad.
4. Add and test Wii U input in isolation, including standard buttons and sticks.
5. Add camera/player movement and timing.
6. Establish reusable graphics, input, audio, filesystem, and diagnostic layers.
7. Integrate game-specific code/assets only after the relevant platform layers have independent tests.
8. Keep diagnostics active during integration and hardware testing.

This is a proposed order, not a claim that later systems are already implemented.

## 6. When debugging may be reduced

Do not strip development diagnostics until:
- The full game build is complete.
- Major systems have passed repeatable hardware tests.
- The final build has been tested through normal play and failure/restart scenarios.
- A separate release configuration has been created and compared against the diagnostic build.

Even then, retain a diagnostic/development configuration so future issues can be investigated without reconstructing the tools.

## 7. Current confirmed milestone

On 2026-12-12, the combined cube/network diagnostic test:
- Connected to the Black phone's Termux receiver and received acknowledgements.
- Reported successful embedded GX2 shader loading.
- Reported successful position and colour vertex-buffer creation.
- Reported populated vertex data and TV/GamePad draw calls.
- Produced a photograph-confirmed multicolour 3D cube on the Wii U GamePad.

The TV draw calls were reported, but independent visual confirmation of the TV output remains outstanding.

The possible upload-time popup mentioning `/vol/content` or `/volume/content` is an unverified user recollection. Keep it recorded as a clue only unless a video or screenshot confirms its exact wording and context.
