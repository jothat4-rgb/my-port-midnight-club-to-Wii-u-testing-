#!/usr/bin/env python3
"""Receive diagnostic UDP packets from the Wii U and acknowledge each packet.

Run in Termux:
    python wiiu-diagnostic-receiver.py
Optional:
    python wiiu-diagnostic-receiver.py 47650
"""
import datetime
import json
import socket
import sys
from pathlib import Path

HOST = "0.0.0.0"
DEFAULT_PORT = 47650
MAX_PACKET = 8192


def now():
    return datetime.datetime.now().astimezone().isoformat(timespec="seconds")


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_PORT
    if not 1 <= port <= 65535:
        raise SystemExit("Port must be between 1 and 65535.")

    log_path = Path(f"wiiu-diagnostics-{datetime.datetime.now():%Y%m%d-%H%M%S}.jsonl")
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        sock.bind((HOST, port))
    except OSError as exc:
        raise SystemExit(f"Could not listen on UDP port {port}: {exc}")

    print("=" * 58)
    print(" WII U DIAGNOSTIC RECEIVER")
    print("=" * 58)
    print(f"Listening on UDP port: {port}")
    print("Bind address: 0.0.0.0 (all phone network interfaces)")
    print(f"Log file: {log_path.resolve()}")
    print("Waiting for Wii U messages. Press Ctrl+C to stop.")
    print("-" * 58)

    seen = set()
    try:
        while True:
            packet, sender = sock.recvfrom(MAX_PACKET)
            received_at = now()
            try:
                message = json.loads(packet.decode("utf-8"))
                if not isinstance(message, dict):
                    raise ValueError("message is not a JSON object")
            except (UnicodeDecodeError, json.JSONDecodeError, ValueError) as exc:
                print(f"[{received_at}] [BAD PACKET] {sender[0]}:{sender[1]} - {exc}")
                continue

            run_id = str(message.get("run_id", "unknown"))
            seq = message.get("seq")
            level = str(message.get("level", "INFO")).upper()
            stage = str(message.get("stage", "unspecified"))
            detail = str(message.get("message", "(no message)"))
            key = (run_id, seq)
            duplicate = key in seen
            seen.add(key)

            record = {
                "received_at": received_at,
                "sender_ip": sender[0],
                "sender_port": sender[1],
                "duplicate": duplicate,
                "message": message,
            }
            with log_path.open("a", encoding="utf-8") as log:
                log.write(json.dumps(record, ensure_ascii=False) + "\n")

            tag = " DUPLICATE" if duplicate else ""
            print(f"[{received_at}] [{level}]{tag} [{stage}] {detail}")
            if "error_code" in message:
                print(f"    error_code: {message['error_code']}")
            if "source" in message:
                print(f"    source: {message['source']}")
            print(f"    from: {sender[0]}:{sender[1]}")

            # ACK only well-formed diagnostic messages with a sequence number.
            if isinstance(seq, int):
                ack = json.dumps({"type": "ack", "run_id": run_id, "seq": seq}).encode("utf-8")
                try:
                    sock.sendto(ack, sender)
                except OSError as exc:
                    print(f"    [ACK SEND FAILED] {exc}")
    except KeyboardInterrupt:
        print("\nReceiver stopped.")
        print(f"Diagnostic log saved at: {log_path.resolve()}")
    finally:
        sock.close()


if __name__ == "__main__":
    main()
