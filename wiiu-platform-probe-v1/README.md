# Wii U Platform Probe v1

This is a separate, disposable platform/API probe. It does not modify or replace the known-good cube/network diagnostic baseline.

## What it checks

- WUT application startup and normal application-loop/exit handling.
- WHB on-screen log console plus OSReport stage messages.
- WUT monotonic timing and cooperative sleep.
- WUT mutex initialization, lock and unlock.
- Opening and reading a tiny known bundled file at `/vol/content/PORT_PROBE.txt`.
- A five-second heartbeat so a later hardware test can observe that the application remains responsive.

## What it does not claim

- It is not the Midnight Club 3 game runtime.
- It does not test Xbox guest memory, generated XBE code, NV2A graphics, audio, controller input, or the game's disc assets.
- It does not yet provide persistent SD-card logging or UDP delivery. Those are separate platform services to add only after their Wii U APIs and failure behavior are validated. The existing network diagnostic test remains the known-good network reference.

## Build

The workflow builds an RPX and WUHB with the same devkitPro WUT container family used by the hardware-tested cube baseline.

## Expected on-screen log stages

`startup`, `debug`, `clock`, `mutex`, `content_file`, `ready`, repeated `heartbeat`, and finally `shutdown`.

A `content_file OPEN FAILED` line is a diagnostic result, not a crash. It gives the exact path and errno for the bundled-content check.
