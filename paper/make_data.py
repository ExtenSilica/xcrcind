#!/usr/bin/env python3
"""Parse the raw simulation and synthesis outputs in data/raw into the CSV files used by the paper."""
import csv
import re
from pathlib import Path

D = Path(__file__).parent / "data"
RAW = D / "raw"
N = 1024  # benchmark buffer length in bytes


def bench(fname):
    rows = []
    for line in (RAW / fname).read_text().splitlines():
        m = re.match(r"BENCH (\w+) (\w+) (\d+)", line)
        if m:
            crc, method, cyc = m.group(1), m.group(2), int(m.group(3))
            rows.append({"crc": crc, "method": method, "cycles": cyc, "cycles_per_byte": round(cyc / N, 3)})
    return rows


def cells(fname):
    out = {}
    for line in (RAW / fname).read_text().splitlines():
        m = re.match(r"\s*(\d+)\s+(\S+)\s*$", line)
        if m:
            out[m.group(2)] = int(m.group(1))
    return out


def fmax(fname):
    return float(re.search(r"([0-9.]+) MHz", (RAW / fname).read_text()).group(1))


def write(name, rows):
    with open(D / name, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)
    print(f"wrote data/{name} ({len(rows)} rows)")


for cfg, fname in (("single_core_nocache", "sim_single_core_nocache.txt"),
                   ("dual_core_cache", "sim_default_dualcore_cache.txt")):
    write(f"cycles_{cfg}.csv", bench(fname))

area = []
for v, label in (("nocfu", "No extension"), ("zbc", "Zbc (NEORV32, iterative)"),
                 ("stock", "NEORV32 example CFU"), ("xcrcind", "Xcrcind CFU")):
    c = cells(f"{v}-stat.txt")
    area.append({"variant": v, "label": label, "lut4": c.get("LUT4", 0), "ff": c.get("TRELLIS_FF", 0),
                 "ebr": c.get("DP16KD", 0), "dsp": c.get("MULT18X18D", 0),
                 "fmax_s1": fmax(f"{v}-fmax-s1.txt"), "fmax_s2": fmax(f"{v}-fmax-s2.txt"),
                 "fmax_s3": fmax(f"{v}-fmax-s3.txt")})
write("area_soc_lfe5u45f.csv", area)

units = []
for v, label in (("xcrcind_cfu_alone", "Xcrcind CFU"), ("clmul_par", "Single-cycle 32x32 clmul")):
    c = cells(f"{v}-stat.txt")
    units.append({"unit": v, "label": label, "lut4": c.get("LUT4", 0), "ff": c.get("TRELLIS_FF", 0),
                  "fmax": fmax(f"{v}-fmax.txt")})
write("area_units.csv", units)
