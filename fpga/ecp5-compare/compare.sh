#!/bin/sh
# Synthesize the same NEORV32 SoC three times for a Lattice ECP5 and compare:
#   nocfu    RISCV_ISA_Xcfu = false
#   stock    RISCV_ISA_Xcfu = true, NEORV32's own example CFU
#   xcrcind  RISCV_ISA_Xcfu = true, rtl/neorv32_cpu_alu_cfu.vhd from this package
#   zbc      RISCV_ISA_Xcfu = false, RISCV_ISA_Zbc = true (ratified carry-less multiply)
# No FPGA board needed: GHDL (VHDL -> Verilog), Yosys (synth_ecp5), nextpnr-ecp5.
#
# Usage: sh fpga/ecp5-compare/compare.sh /path/to/neorv32 [outdir]
#   DEVICE (default 45k), PACKAGE (CABGA381), SPEED (6), FREQ (100), SEEDS ("1 2 3"),
#   VARIANTS ("nocfu stock xcrcind zbc")
set -eu
PKG="$(cd "$(dirname "$0")/../.." && pwd)"
NEORV32="$(cd "${1:?usage: compare.sh /path/to/neorv32 [outdir]}" && pwd)"
OUT="$(mkdir -p "${2:-$PWD/ecp5-compare-results}" && cd "${2:-$PWD/ecp5-compare-results}" && pwd)"
DEVICE="${DEVICE:-45k}"; PACKAGE="${PACKAGE:-CABGA381}"; SPEED="${SPEED:-6}"; FREQ="${FREQ:-100}"; SEEDS="${SEEDS:-1 2 3}"; VARIANTS="${VARIANTS:-nocfu stock xcrcind zbc}"
YOSYS="${YOSYS:-$(command -v yosys || command -v yowasp-yosys)}"
NEXTPNR="${NEXTPNR:-$(command -v nextpnr-ecp5 || command -v yowasp-nextpnr-ecp5)}"
WORK="$OUT/work"

for v in $VARIANTS; do
  rm -rf "$WORK/$v"; mkdir -p "$WORK/$v"
  cp -a "$NEORV32/rtl" "$WORK/$v/"
  xcfu=true; zbc=false
  case "$v" in nocfu) xcfu=false ;; zbc) xcfu=false; zbc=true ;; esac
  sed "s/@XCFU@/$xcfu/; s/@ZBC@/$zbc/" "$PKG/fpga/ecp5-compare/soc_wrapper.vhd.in" > "$WORK/$v/rtl/verilog/soc_wrapper.vhd"
  [ "$v" = xcrcind ] && cp "$PKG/rtl/neorv32_cpu_alu_cfu.vhd" "$WORK/$v/rtl/core/neorv32_cpu_alu_cfu.vhd"
  rm -rf "$WORK/$v/rtl/verilog/build" "$WORK/$v/rtl/verilog/soc_wrapper.v"   # never reuse an old conversion
  echo "== $v: VHDL -> Verilog"
  make -C "$WORK/$v/rtl/verilog" WRAPPER=soc_wrapper convert > "$OUT/$v-convert.log" 2>&1
  echo "== $v: synth_ecp5"
  # relative paths from $OUT: YoWASP tools only see the current directory tree (and map /tmp privately)
  (cd "$OUT" && "$YOSYS" -q -l "$v-yosys.log" -p "read_verilog work/$v/rtl/verilog/soc_wrapper.v; synth_ecp5 -top soc_wrapper -json $v.json; tee -o $v-stat.txt stat" > /dev/null)
  for s in $SEEDS; do
    echo "== $v: nextpnr seed $s"
    (cd "$OUT" && "$NEXTPNR" --"$DEVICE" --package "$PACKAGE" --speed "$SPEED" --json "$v.json" \
      --freq "$FREQ" --timing-allow-fail --seed "$s" > "$v-pnr-s$s.log" 2>&1)
  done
done

cell() { awk -v c="$2" '$2 == c { print $1; f=1 } END { if (!f) print 0 }' "$OUT/$1-stat.txt"; }
fmax() { for s in $SEEDS; do grep "Max frequency for clock" "$OUT/$1-pnr-s$s.log" | tail -n 1 | sed 's/.*: \([0-9.]*\) MHz.*/\1/'; done | tr '\n' ' '; }  # last = post-route
printf "\n%-8s %7s %7s %7s %7s  %s\n" variant LUT4 FF DP16KD MULT18 "Fmax MHz per seed"
for v in $VARIANTS; do
  printf "%-8s %7s %7s %7s %7s  %s\n" "$v" "$(cell $v LUT4)" "$(cell $v TRELLIS_FF)" "$(cell $v DP16KD)" "$(cell $v MULT18X18D)" "$(fmax $v)"
done
