#!/bin/sh
# Runs the Xcrcind CFU unit testbench with GHDL (VHDL-2008).
# Usage: sh rtl/tb/run_ghdl.sh    (from the package root)
set -eu
cd "$(dirname "$0")"
GHDL="${GHDL:-ghdl}"
mkdir -p build
$GHDL -a --std=08 --workdir=build xcrcind_vectors_pkg.vhd ../neorv32_cpu_alu_cfu.vhd xcrcind_cfu_tb.vhd
$GHDL -e --std=08 --workdir=build xcrcind_cfu_tb
$GHDL -r --std=08 --workdir=build xcrcind_cfu_tb --assert-level=error
