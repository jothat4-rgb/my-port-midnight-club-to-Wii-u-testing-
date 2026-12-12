# Wii U Network Diagnostic Test 1

This is a separate, minimal UDP connectivity test. It does not replace or modify the existing color or Cube Test 11 projects.

## Network destination

The test sends UDP diagnostic JSON to the Black phone at **10.197.195.254**, port **47650**. The Black phone must be connected to the White phone hotspot, and the Wii U must be connected to that same hotspot.

## Behavior

- Creates a UDP socket using WUT's standard socket API.
- Sends four numbered diagnostic messages.
- Waits up to two seconds for each ACK and retries up to three times.
- Writes diagnostic stages and socket errno values to the Wii U debug output.
- Shows green on both displays if every message is acknowledged; otherwise red.

The receiver's JSONL file on the Black phone is the persistent log for this first connectivity test. This version does not yet claim to save a local Wii U SD-card log.

## Build

GitHub Actions workflow: .github/workflows/wiiu-diagnostic-test-v1.yml

Artifact: wiiu-network-diagnostic-test-v1
