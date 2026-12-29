#!/usr/bin/env python3
"""
ATK-DNESP32S3 Audio DSP Workstation — PC Companion Sync & Telemetry Tool

Features:
  1. sync-wav   : Automatically download all new WAV recordings from ESP32-S3 TF Card to PC.
  2. record-csv : Stream real-time binary WebSocket telemetry (RMS, Pitch, Note, IMU, FFT peak,
                  DSP CPU load) and log to a timestamped CSV file on your PC.
  3. remote     : Send real-time DSP parameter commands from PC terminal.

Usage:
  1. Connect your PC Wi-Fi to SSID: ATK-DSP-Studio (Password: 12345678)
  2. Install optional websocket dependency:  pip install websocket-client
  3. Run:
       python dsp_sync_studio.py sync-wav --out ./recordings
       python dsp_sync_studio.py record-csv --seconds 30 --out ./telemetry.csv
       python dsp_sync_studio.py remote --source 2 --fx 1 --cutoff 1800
"""

import argparse
import csv
import json
import os
import struct
import sys
import time
import urllib.parse
import urllib.request

DEFAULT_HOST = "192.168.4.1"
PKT_MAGIC = 0x53505344  # "DSPS"
# Header layout matching ws_telemetry_pkt_t in web_studio.c (72 bytes before scope/fft)
HDR_FMT = "<IIfffffffffffIHBBBBBB8s"
HDR_SIZE = struct.calcsize(HDR_FMT)


def sync_wav_files(host: str, out_dir: str) -> None:
    os.makedirs(out_dir, exist_ok=True)
    url = f"http://{host}/api/files"
    print(f"[SYNC] Fetching file list from {url} ...")
    with urllib.request.urlopen(url, timeout=5) as resp:
        data = json.loads(resp.read().decode("utf-8"))

    if not data.get("mounted"):
        print("[SYNC] TF Card is not mounted on the ESP32-S3 board.")
        return

    files = data.get("files", [])
    if not files:
        print("[SYNC] No WAV recordings found in /sdcard/DSP_REC/.")
        return

    downloaded = 0
    for item in files:
        name = item["name"]
        size = item["size"]
        local_path = os.path.join(out_dir, name)
        if os.path.exists(local_path) and os.path.getsize(local_path) == size:
            print(f"  [SKIP] {name} already synced ({size} bytes)")
            continue
        dl_url = f"http://{host}/api/download?name={urllib.parse.quote(name)}"
        print(f"  [GET ] {name} ({size / 1024:.1f} KB) -> {local_path}")
        urllib.request.urlretrieve(dl_url, local_path)
        downloaded += 1

    print(f"[SYNC] Done! {downloaded} new file(s) synced to {os.path.abspath(out_dir)}")


def stream_telemetry_csv(host: str, seconds: float, out_csv: str) -> None:
    try:
        import websocket  # type: ignore
    except ImportError:
        print("Please install websocket-client first:  pip install websocket-client")
        sys.exit(1)

    ws_url = f"ws://{host}/ws"
    print(f"[TELEM] Connecting to {ws_url} for {seconds:.1f}s -> {out_csv}")
    ws = websocket.create_connection(ws_url, timeout=5)
    t_end = time.time() + seconds
    rows = 0

    with open(out_csv, "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow([
            "pc_time", "frame_id", "rms_dbfs", "peak_dbfs", "dominant_hz", "note",
            "cutoff_hz", "filter_q", "pitch_deg", "roll_deg", "pot_norm",
            "proximity", "dsp_cpu_us", "source_mode", "fx_preset", "flags"
        ])

        while time.time() < t_end:
            raw = ws.recv()
            if not isinstance(raw, (bytes, bytearray)) or len(raw) < HDR_SIZE + 480 + 128:
                continue
            unpacked = struct.unpack_from(HDR_FMT, raw, 0)
            magic = unpacked[0]
            if magic != PKT_MAGIC:
                continue
            (
                _magic, frame_id, rms, peak, hz, cutoff, q,
                _del_ms, _fb, _mix, pitch, roll, pot,
                cpu_us, prox, src, _flt, fx, _wave, _step, flags, note_raw
            ) = unpacked
            note = note_raw.split(b"\x00", 1)[0].decode("ascii", errors="ignore")
            writer.writerow([
                f"{time.time():.3f}", frame_id, f"{rms:.2f}", f"{peak:.2f}", f"{hz:.2f}", note,
                f"{cutoff:.1f}", f"{q:.2f}", f"{pitch:.2f}", f"{roll:.2f}", f"{pot:.3f}",
                prox, cpu_us, src, fx, flags
            ])
            rows += 1
            if rows % 25 == 0:
                print(f"  frames={rows} | RMS={rms:5.1f}dB | Pitch={hz:6.1f}Hz ({note:3s}) | DSP={cpu_us}us")

    ws.close()
    print(f"[TELEM] Saved {rows} telemetry frames to {os.path.abspath(out_csv)}")


def send_remote_cmd(host: str, args: argparse.Namespace) -> None:
    try:
        import websocket  # type: ignore
    except ImportError:
        print("Please install websocket-client first:  pip install websocket-client")
        sys.exit(1)

    payload = {"cmd": "set"}
    if args.source is not None: payload["source"] = args.source
    if args.fx is not None:     payload["fx"] = args.fx
    if args.filter is not None: payload["filter"] = args.filter
    if args.cutoff is not None: payload["cutoff"] = args.cutoff
    if args.q is not None:      payload["q"] = args.q
    if args.bpm is not None:    payload["bpm"] = args.bpm

    ws = websocket.create_connection(f"ws://{host}/ws", timeout=5)
    ws.send(json.dumps(payload))
    ws.close()
    print(f"[REMOTE] Sent: {json.dumps(payload)}")


def main() -> None:
    p = argparse.ArgumentParser(description="ATK-DNESP32S3 Audio DSP Studio PC Sync Client")
    p.add_argument("--host", default=DEFAULT_HOST, help="ESP32-S3 IP (default: 192.168.4.1)")
    sub = p.add_subparsers(dest="command", required=True)

    p_sync = sub.add_parser("sync-wav", help="Sync all TF card WAV recordings to PC")
    p_sync.add_argument("--out", default="./dsp_recordings", help="Destination folder")

    p_csv = sub.add_parser("record-csv", help="Stream live WebSocket telemetry to CSV")
    p_csv.add_argument("--seconds", type=float, default=15.0, help="Capture duration in seconds")
    p_csv.add_argument("--out", default="./dsp_telemetry.csv", help="Output CSV path")

    p_rem = sub.add_parser("remote", help="Adjust DSP parameters remotely")
    p_rem.add_argument("--source", type=int, choices=[0, 1, 2])
    p_rem.add_argument("--fx", type=int, choices=[0, 1, 2, 3, 4, 5])
    p_rem.add_argument("--filter", type=int, choices=[0, 1, 2, 3, 4])
    p_rem.add_argument("--cutoff", type=float)
    p_rem.add_argument("--q", type=float)
    p_rem.add_argument("--bpm", type=float)

    args = p.parse_args()
    if args.command == "sync-wav":
        sync_wav_files(args.host, args.out)
    elif args.command == "record-csv":
        stream_telemetry_csv(args.host, args.seconds, args.out)
    elif args.command == "remote":
        send_remote_cmd(args.host, args)


if __name__ == "__main__":
    main()
