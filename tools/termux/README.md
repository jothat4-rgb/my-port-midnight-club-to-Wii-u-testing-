# Wii U diagnostic receiver for Termux

This is the phone-side receiver for the Wii U development diagnostics.

## What it does

- Listens for UDP packets on port **47650** on all network interfaces.
- Prints each received diagnostic message in Termux.
- Saves every valid JSON message to a timestamped `.jsonl` log file.
- Sends an acknowledgement (ACK) back to the Wii U for messages that contain an integer `seq` field.
- Marks repeated sequence numbers as duplicates, which helps identify retries.

## Run it on the main Android phone

1. Connect the main phone to the **second phone's hotspot** (the same hotspot used by the Wii U).
2. Open Termux.
3. Make sure Python is installed. If needed, run: `pkg install python`
4. Download this file from the repository:
   `tools/termux/wiiu-diagnostic-receiver.py`
5. In Termux, go to the folder containing the downloaded file and run:

   ```sh
   python wiiu-diagnostic-receiver.py
   ```

   The default listening port is UDP 47650. A different port can be supplied, for example:
   `python wiiu-diagnostic-receiver.py 47650`

## Find the main phone's hotspot-side IP address

While connected to the second phone's hotspot, run:

```sh
ip -4 addr
```

Find the IPv4 address on the Wi-Fi interface. Do not use `127.0.0.1`. The Wii U sender will need the main phone's Wi-Fi IP address and UDP port **47650**.

Android interface names vary, so the Wi-Fi interface may not be named `wlan0`.

## Message format

The Wii U sender will send JSON datagrams such as:

```json
{
  "run_id": "cube-diagnostic-001",
  "seq": 1,
  "level": "ERROR",
  "stage": "shader_load",
  "message": "WHBGfxLoadGFDShaderGroup returned false",
  "error_code": 0,
  "source": "source/main.c:123"
}
```

The values above are examples. They are not actual test results.

The receiver replies to numbered messages with a JSON ACK containing the same `run_id` and `seq`. The Wii U sender must implement retries and a timeout; UDP by itself does not guarantee delivery.

## Important

This receiver does not change or replace the current Wii U cube test. It is a separate first step. The Wii U sender will be added only after the receiver and the Wii U networking API have both been checked.
