#!/usr/bin/env python3
"""Generate the paper's plots (vector PDF) from data/*.csv."""
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter, NullFormatter

ROOT = Path(__file__).parent
D, F = ROOT / "data", ROOT / "figs"
F.mkdir(exist_ok=True)

# validated categorical slots (light mode), fixed order
BLUE, ORANGE, AQUA, YELLOW = "#2a78d6", "#eb6834", "#1baf7a", "#eda100"
INK, INK2, GRID = "#0b0b0b", "#52514e", "#d9d8d4"

plt.rcParams.update({
    "font.family": "serif", "font.serif": ["STIXGeneral", "DejaVu Serif"], "mathtext.fontset": "stix",
    "font.size": 8, "axes.labelsize": 8, "xtick.labelsize": 7.5, "ytick.labelsize": 7.5, "legend.fontsize": 8,
    "axes.edgecolor": INK2, "axes.labelcolor": INK, "xtick.color": INK2, "ytick.color": INK,
    "axes.linewidth": 0.6, "xtick.major.width": 0.6, "ytick.major.width": 0.6,
    "axes.spines.top": False, "axes.spines.right": False, "pdf.fonttype": 42, "savefig.bbox": "tight",
    "savefig.pad_inches": 0.02,
})
COL_W = 3.45  # IEEE column width in inches


def load(name):
    with open(D / name) as f:
        return list(csv.DictReader(f))


cyc = {(r["crc"], r["method"]): float(r["cycles_per_byte"]) for r in load("cycles_single_core_nocache.csv")}
area = {r["variant"]: r for r in load("area_soc_lfe5u45f.csv")}
units = {r["unit"]: r for r in load("area_units.csv")}
num = FuncFormatter(lambda v, _: f"{v:g}")

# ---------------------------------------------------------------- Fig: cycles per byte
methods = [("bitwise", "Bitwise software"), ("table", "Table (1 KB)"), ("slice4", "Slicing-by-4 (4 KB)"),
           ("zbc", "Zbc clmul"), ("xcrcind", "Xcrcind")]
fig, ax = plt.subplots(figsize=(COL_W, 1.85))
for i, (m, label) in enumerate(methods):
    y = len(methods) - 1 - i
    ax.axhline(y, color=GRID, lw=0.5, zorder=0)
    for crc, color, marker, dy in (("crc32", BLUE, "o", 0.13), ("modbus", ORANGE, "s", -0.13)):
        if (crc, m) in cyc:
            v = cyc[(crc, m)]
            ax.plot(v, y + dy, marker=marker, ms=4.6, color=color, mec="white", mew=0.6, ls="none", zorder=3)
            if m in ("xcrcind", "zbc"):
                ax.annotate(f"{v:.1f}", (v, y + dy), xytext=(5, 0), textcoords="offset points",
                            va="center", fontsize=7, color=INK)
ax.set_yticks(range(len(methods)))
ax.set_yticklabels([lbl for _, lbl in reversed(methods)])
ax.get_yticklabels()[0].set_fontweight("bold")
ax.set_xscale("log")
ax.set_xlim(3, 300)
ax.set_xticks([3, 5, 10, 20, 50, 100, 200])
ax.xaxis.set_major_formatter(num)
ax.xaxis.set_minor_formatter(NullFormatter())
ax.set_xlabel("Cycles per byte (log scale, lower is better)")
ax.set_ylim(-0.6, len(methods) - 0.4)
ax.tick_params(axis="y", length=0)
ax.spines["left"].set_visible(False)
h1, = ax.plot([], [], "o", color=BLUE, ms=4.6, label="CRC-32")
h2, = ax.plot([], [], "s", color=ORANGE, ms=4.6, label="CRC-16/MODBUS")
ax.legend(handles=[h1, h2], loc="lower right", frameon=False, handletextpad=0.3, borderaxespad=0.1)
fig.savefig(F / "cycles_per_byte.pdf")
plt.close(fig)

# ---------------------------------------------------------------- Fig: area vs speed
base = int(area["nocfu"]["lut4"])
pts = [("Table (1 KB ROM)", 0, cyc[("crc32", "table")], INK2, (6, 2)),
       ("Slicing-by-4 (4 KB ROM)", 0, cyc[("crc32", "slice4")], INK2, (6, -6)),
       ("Zbc (iterative clmul)", int(area["zbc"]["lut4"]) - base, cyc[("crc32", "zbc")], INK2, (6, 3)),
       ("Xcrcind", int(area["xcrcind"]["lut4"]) - base, cyc[("crc32", "xcrcind")], BLUE, (6, 3))]
fig, ax = plt.subplots(figsize=(COL_W, 1.95))
clmul = int(units["clmul_par"]["lut4"])
ax.axvspan(clmul, 1150, color="#f1f0ec", zorder=0, lw=0)
ax.axvline(clmul, color=INK2, lw=0.7, ls=(0, (3, 2)), zorder=1)
ax.text(clmul + 12, 44, "reference\nsingle-cycle\nclmul unit:\n" + f"{clmul} LUT4", fontsize=6.8, color=INK2, va="top")
for label, x, y, color, off in pts:
    ax.plot(x, y, "o", ms=5.2 if color == BLUE else 4.6, color=color, mec="white", mew=0.6, zorder=3)
    ax.annotate(label, (x, y), xytext=off, textcoords="offset points", fontsize=7,
                color=INK, fontweight="bold" if color == BLUE else "normal", va="center")
ax.set_yscale("log")
ax.set_ylim(3.5, 50)
ax.set_yticks([4, 5, 10, 20, 40])
ax.yaxis.set_major_formatter(num)
ax.yaxis.set_minor_formatter(NullFormatter())
ax.set_xlim(-40, 1150)
ax.set_xlabel("LUT4 added to the NEORV32 SoC (ECP5)")
ax.set_ylabel("CRC-32 cycles per byte")
ax.grid(axis="y", color=GRID, lw=0.5)
ax.set_axisbelow(True)
fig.savefig(F / "area_vs_speed.pdf")
plt.close(fig)

# ---------------------------------------------------------------- Fig: CPU load vs baud rate at 4 MHz
F_CLK = 4e6
BITS_PER_CHAR = 11  # Modbus RTU: start + 8 data + parity + stop
bauds = [9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600]
series = [("bitwise", "Bitwise", YELLOW, "D"), ("table", "Table", AQUA, "^"), ("zbc", "Zbc", ORANGE, "s"),
          ("xcrcind", "Xcrcind", BLUE, "o")]
fig, ax = plt.subplots(figsize=(COL_W, 2.05))
ax.axhline(100, color=INK2, lw=0.7, ls=(0, (3, 2)))
ax.text(9600, 118, "CPU saturated", fontsize=6.8, color=INK2, va="bottom")
for m, label, color, marker in series:
    load_pct = [cyc[("modbus", m)] * b / BITS_PER_CHAR / F_CLK * 100 for b in bauds]
    ax.plot(bauds, load_pct, color=color, lw=1.6, marker=marker, ms=3.6, mec="white", mew=0.5,
            label=label, zorder=3 if m == "xcrcind" else 2)
    if m == "xcrcind":
        ax.annotate(f"{load_pct[4]:.1f} % at 115.2k", (bauds[4], load_pct[4]), xytext=(4, -8),
                    textcoords="offset points", fontsize=6.8, color=INK, fontweight="bold")
ax.axvline(115200, color=GRID, lw=0.6, zorder=0)
ax.set_xscale("log")
ax.set_yscale("log")
ax.set_xticks([9600, 19200, 38400, 115200, 230400, 460800, 921600])
ax.set_xticklabels(["9.6k", "19.2k", "38.4k", "115.2k", "230.4k", "460.8k", "921.6k"])
ax.xaxis.set_minor_formatter(NullFormatter())
ax.set_xlim(8000, 1.1e6)
ax.set_ylim(0.08, 600)
ax.set_yticks([0.1, 1, 10, 100])
ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g} %"))
ax.set_xlabel("Modbus RTU line rate (bit/s)")
ax.set_ylabel("CPU time on CRC-16")
ax.legend(loc="upper left", frameon=False, ncol=4, bbox_to_anchor=(0, 1.16), handlelength=1.6, columnspacing=1.0)
ax.grid(axis="y", color=GRID, lw=0.5)
ax.set_axisbelow(True)
fig.savefig(F / "cpu_load_modbus.pdf")
plt.close(fig)

# numbers quoted in the text
for m, *_ in series:
    print(f"115.2k @4MHz {m}: {cyc[('modbus', m)] * 115200 / BITS_PER_CHAR / F_CLK * 100:.2f} %")
for m, _ in methods:
    print(f"1 MiB @50MHz {m}: {cyc[('crc32', m)] * 1048576 / 50e6:.3f} s")
print("figures written to", F)
