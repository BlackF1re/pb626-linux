#!/usr/bin/env python3
"""Summarize PB626 internal cell measurements, not USB input charge.

Pass rotated CSV first, current CSV second. Uses only Python stdlib.
No cross-boot inference; lost/invalid intervals are counted, not filled.
"""
import argparse
import csv
import json
import sys
from pathlib import Path

RATES = {25, 50, 100, 200}
MASK = (1 << 32) - 1
FIELDS = (
    "epoch", "boottime_s", "awake_s", "usb", "raw_soc", "soc_milli_pct",
    "capacity_uAh", "voltage_uV", "current_uA", "usb_voltage_uV",
    "usb_current_uA", "full", "charge_count", "discharge_count", "raw_adc_hz",
    "soh_capacity_uAh", "soh_observations", "soh_source",
)


def parse(row):
    try:
        v = {key: int(row[key]) for key in FIELDS}
        v["boot_id"] = row["boot_id"]
        v["status"] = row["status"]
        if (not v["boot_id"] or v["boottime_s"] < v["awake_s"] or
                v["awake_s"] < 0 or v["raw_adc_hz"] not in RATES or
                not 0 <= v["charge_count"] <= MASK or
                not 0 <= v["discharge_count"] <= MASK or
                not 0 <= v["raw_soc"] <= 100 or
                not 0 <= v["soc_milli_pct"] <= 100000 or
                v["usb"] not in (0, 1) or v["full"] not in (0, 1) or
                v["status"] == "absent"):
            return None
        return v
    except (ValueError, KeyError, TypeError):
        return None


def delta(a, b):
    if a["boot_id"] != b["boot_id"] or a["raw_adc_hz"] != b["raw_adc_hz"]:
        return None
    elapsed = b["boottime_s"] - a["boottime_s"]
    awake = b["awake_s"] - a["awake_s"]
    if not 0 <= elapsed <= 86400 or not 0 <= awake <= elapsed + 1:
        return None
    scale = 2048 * (200 // b["raw_adc_hz"])
    incoming = ((b["charge_count"] - a["charge_count"]) & MASK) * scale
    outgoing = ((b["discharge_count"] - a["discharge_count"]) & MASK) * scale
    # Generous 2 A bound with 300 uAh sampling allowance. Reject reset-like
    # deltas and never bridge a gap of unknown rate or battery identity.
    if incoming + outgoing > (elapsed * 2000000 // 3600 + 300) * 45:
        return None
    if elapsed == 0 and (incoming or outgoing):
        return None
    return incoming, outgoing, elapsed


def summarize(rows):
    incoming = outgoing = duration = accepted = gaps = records = 0
    previous = latest = None
    voltage_min = voltage_max = None
    for row in rows:
        records += 1
        v = parse(row)
        if v is None:
            gaps += 1
            previous = None
            continue
        latest = v
        voltage = v["voltage_uV"]
        if 2000000 <= voltage <= 5000000:
            voltage_min = voltage if voltage_min is None else min(voltage_min, voltage)
            voltage_max = voltage if voltage_max is None else max(voltage_max, voltage)
        if previous is not None:
            result = delta(previous, v)
            if result is None:
                gaps += 1
            else:
                ci, co, seconds = result
                incoming += ci
                outgoing += co
                duration += seconds
                accepted += int(seconds > 0)
        previous = v
    return {
        "records": records, "accepted_intervals": accepted,
        "unusable_intervals_or_rows": gaps,
        "covered_hours": round(duration / 3600, 3),
        "cell_charge_mAh": round(incoming / 45000, 3),
        "cell_discharge_mAh": round(outgoing / 45000, 3),
        "cell_voltage_min_mV": None if voltage_min is None else voltage_min / 1000,
        "cell_voltage_max_mV": None if voltage_max is None else voltage_max / 1000,
        "latest": latest,
    }


def rows(paths):
    for path in paths:
        with path.open(newline="", encoding="ascii", errors="replace") as f:
            yield from csv.DictReader(f)


def self_test():
    a = {k: "0" for k in FIELDS}
    a.update(boot_id="a", status="charging", raw_adc_hz="100", raw_soc="80",
             soc_milli_pct="80000", voltage_uV="4100000", usb="1",
             charge_count=str(MASK-9), discharge_count="100")
    b = dict(a, boottime_s="60", awake_s="60", charge_count="10", discharge_count="105")
    result = delta(parse(a), parse(b))
    assert result == (20 * 4096, 5 * 4096, 60)
    assert delta(parse(b), parse(dict(b, boot_id="b"))) is None
    assert delta(parse(b), parse(dict(b, raw_adc_hz="25"))) is None
    assert delta(parse(b), parse(dict(b, boottime_s="120", charge_count="0"))) is None
    report = summarize([a, b, dict(b, raw_adc_hz="0"), b])
    assert report["accepted_intervals"] == 1
    assert report["unusable_intervals_or_rows"] == 1
    assert report["cell_charge_mAh"] == 1.82
    assert report["cell_discharge_mAh"] == 0.455
    assert parse(dict(a, status="absent")) is None
    print("Battery history counter wrap, gaps and cell charge tests passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", nargs="*", type=Path, help="oldest file first")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return
    if not args.csv:
        parser.error("provide at least one CSV file")
    json.dump(summarize(rows(args.csv)), sys.stdout, indent=2)
    print()


if __name__ == "__main__":
    main()
