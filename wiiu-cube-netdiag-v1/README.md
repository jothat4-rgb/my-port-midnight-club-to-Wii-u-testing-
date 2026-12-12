> [!CAUTION]
> **KNOWN-GOOD HARDWARE-TESTED BASELINE — DO NOT MODIFY OR OVERWRITE.** The Wii U GamePad successfully displayed the 3D cube on 2026-12-12. Make a separate version/folder for experiments. Read the [DO NOT TOUCH baseline record](../../docs/DO_NOT_TOUCH_KNOWN_GOOD_WIIU_CUBE_BASELINE.md) before changing anything.

# Wii U Cube + Network Diagnostic Test 1

This is a separate test. It does not replace the known-good color test, Cube Test 11, or Network Diagnostic Test 1.

## What it tests
1. Starts the UDP diagnostic connection to the Black phone at 10.197.195.254:47650.
2. Sends a separate acknowledged message for each major graphics stage.
3. Validates the embedded official GX2 shader header and records whether `WHBGfxLoadGFDShaderGroup` succeeds.
4. Checks creation of the position and colour GX2R vertex buffers.
5. Checks the first buffer locks and records when TV/GamePad draw calls begin.
6. Continues rendering the rotating cube when shader and buffers are ready.

## Screen result
- Green: network messages acknowledged and cube reached the draw loop.
- Red: network or graphics setup failed; inspect the Termux stage messages and Wii U OSReport.
- Amber: shader and buffers initialized, but the full end-to-end success condition was not met.

The test reports local diagnostics through OSReport as well as acknowledged UDP messages. This version does not yet write a persistent log to the Wii U SD card.

## Build
GitHub Actions workflow: `.github/workflows/wiiu-cube-netdiag-v1.yml`
Artifact: `wiiu-cube-network-diagnostic-test-v1`
