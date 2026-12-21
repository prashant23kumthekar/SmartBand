#!/usr/bin/env python3
"""Capture live heart rate from a Fitbit Air (or any BLE HR device).

Uses the standard Bluetooth Heart Rate Service (0x180D) /
Heart Rate Measurement characteristic (0x2A37). No account, no cloud.

Before running: in Google Health, open the Fitbit Air device page ->
Share heart rate -> turn on "Always visible" (wording may vary).

Usage:
    pip install bleak
    python3 fitbit_air_capture.py --scan          # list HR devices nearby
    python3 fitbit_air_capture.py --minutes 10    # record to CSV
    python3 fitbit_air_capture.py --address AA:BB:CC:DD:EE:FF --out run1.csv

CSV columns: timestamp_iso, epoch_s, hr_bpm, rr_ms (';'-joined, may be
empty), sensor_contact (0/1/blank), energy_expended_kj (may be blank),
raw_hex (full notification, for debugging parser assumptions).

IMPORTANT, from independent captures of the Fitbit Air: the broadcast is
heavily smoothed whole-number bpm at ~1 s, may lag real HR changes by
9-15 s, RR intervals may be absent or derived from the rounded bpm, and
it may keep broadcasting the last value after removal. Treat it as a
comparator for steady-state HR trend, NOT as HRV/IBI ground truth, and
check rr_ms in your first capture before planning any HRV use.
"""
import argparse
import asyncio
import csv
import struct
import sys
import time
from datetime import datetime, timezone

HR_SERVICE = "0000180d-0000-1000-8000-00805f9b34fb"
HR_MEASUREMENT = "00002a37-0000-1000-8000-00805f9b34fb"


def parse_hr_measurement(data: bytes) -> dict:
    """Parse a 0x2A37 Heart Rate Measurement notification (Bluetooth SIG)."""
    if len(data) < 2:
        raise ValueError("packet too short")
    flags = data[0]
    hr_is_16bit = flags & 0x01
    contact_bits = (flags >> 1) & 0x03  # 0/1 = not supported, 2 = no contact, 3 = contact
    has_energy = bool(flags & 0x08)
    has_rr = bool(flags & 0x10)
    offset = 1
    if hr_is_16bit:
        hr_bpm = struct.unpack_from("<H", data, offset)[0]
        offset += 2
    else:
        hr_bpm = data[offset]
        offset += 1
    energy = None
    if has_energy:
        energy = struct.unpack_from("<H", data, offset)[0]
        offset += 2
    rr_ms = []
    if has_rr:
        while offset + 2 <= len(data):
            raw = struct.unpack_from("<H", data, offset)[0]
            offset += 2
            rr_ms.append(round(raw * 1000.0 / 1024.0, 1))  # units of 1/1024 s
    contact = {2: 0, 3: 1}.get(contact_bits)
    return {
        "hr_bpm": hr_bpm,
        "rr_ms": rr_ms,
        "sensor_contact": contact,
        "energy_expended_kj": energy,
    }


async def scan(timeout: float = 10.0):
    from bleak import BleakScanner

    print(f"Scanning {timeout:.0f}s for Heart Rate Service (0x180D) devices...")
    devices = await BleakScanner.discover(timeout=timeout, service_uuids=[HR_SERVICE])
    if not devices:
        print("None found. Check: Share heart rate is on, band is worn/awake,")
        print("phone app is not holding the only connection, and you are in range.")
        return []
    for d in devices:
        print(f"  {d.address}  {d.name or '(no name)'}")
    return devices


async def record(address: str | None, minutes: float, out_path: str):
    from bleak import BleakClient, BleakScanner

    if address is None:
        devices = await scan()
        if not devices:
            return 1
        address = devices[0].address
        print(f"Using first device: {address} ({devices[0].name or 'no name'})")

    deadline = time.monotonic() + minutes * 60
    rows = 0
    rr_packets = 0
    with open(out_path, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(
            ["timestamp_iso", "epoch_s", "hr_bpm", "rr_ms",
             "sensor_contact", "energy_expended_kj", "raw_hex"]
        )

        def on_notify(_sender, data: bytearray):
            nonlocal rows, rr_packets
            now = time.time()
            try:
                parsed = parse_hr_measurement(bytes(data))
            except Exception as exc:  # keep raw packet even if parse fails
                print(f"parse error {exc}: {bytes(data).hex()}", file=sys.stderr)
                return
            rows += 1
            if parsed["rr_ms"]:
                rr_packets += 1
            writer.writerow([
                datetime.fromtimestamp(now, tz=timezone.utc).isoformat(),
                f"{now:.3f}",
                parsed["hr_bpm"],
                ";".join(str(v) for v in parsed["rr_ms"]),
                "" if parsed["sensor_contact"] is None else parsed["sensor_contact"],
                "" if parsed["energy_expended_kj"] is None else parsed["energy_expended_kj"],
                bytes(data).hex(),
            ])
            f.flush()
            print(f"\r{parsed['hr_bpm']} bpm  packets={rows}  rr_packets={rr_packets}",
                  end="", flush=True)

        async with BleakClient(address) as client:
            print(f"Connected to {address}. Recording {minutes:g} min -> {out_path}")
            print("Wear it and move: rest -> walk -> stairs/run -> rest shows lag clearly.")
            await client.start_notify(HR_MEASUREMENT, on_notify)
            while time.monotonic() < deadline:
                await asyncio.sleep(0.5)
            await client.stop_notify(HR_MEASUREMENT)
    print(f"\nDone: {rows} packets, {rr_packets} with RR intervals, saved to {out_path}")
    if rows and rr_packets == 0:
        print("No RR intervals broadcast: usable for HR trend comparison only, not HRV.")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--scan", action="store_true", help="list nearby HR devices and exit")
    ap.add_argument("--address", help="BLE address (default: first HR device found)")
    ap.add_argument("--minutes", type=float, default=10.0)
    ap.add_argument("--out", default=None, help="output CSV (default: timestamped)")
    args = ap.parse_args()
    if args.scan:
        asyncio.run(scan())
        return 0
    out = args.out or f"fitbit_air_{datetime.now():%Y%m%d_%H%M%S}.csv"
    return asyncio.run(record(args.address, args.minutes, out))


if __name__ == "__main__":
    raise SystemExit(main())
