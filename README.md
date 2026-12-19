# Xcrcind — CRC instructions for industrial protocols

Six RISC-V instructions that update a **CRC-16/MODBUS** or **CRC-32** (Ethernet, zlib, PNG) state with 1, 2 or 4 bytes at a time. Built for small embedded cores that speak Modbus RTU, Ethernet or check firmware images, where a software CRC costs tens of cycles per byte.

**ISA:** RV32I or later · **Standard status:** custom · **Opcode:** CUSTOM-0, `funct7 = 0` · **License:** Apache-2.0

**DOI:** [10.5281/zenodo.25167797](https://doi.org/10.5281/zenodo.25167797) · **Paper:** [10.5281/zenodo.25400379](https://doi.org/10.5281/zenodo.25400379)

| Mnemonic | funct3 | Operation |
| --- | --- | --- |
| `crc16m.b` / `.h` / `.w` | 000 / 001 / 010 | CRC-16/MODBUS state `rs1[15:0]` + 1 / 2 / 4 bytes of `rs2` |
| `crc32.b` / `.h` / `.w` | 100 / 101 / 110 | CRC-32 state `rs1` + 1 / 2 / 4 bytes of `rs2` |

Full definition: [`docs/spec.md`](docs/spec.md). Resumo em português: [`docs/LEIAME.md`](docs/LEIAME.md).

## Results

CRC-32 and CRC-16/MODBUS over 1024 bytes take 5,781 cycles and 71.954 µs with the extension (ExtenSilica server, NEORV32 v1.13.8.2, ECP5 LFE5U-45F, five place-and-route seeds).

- **4.2× faster** in time than the fastest software we know, which has **4 KB of tables** (slicing-by-4 for CRC-32; CRC-16 folded a word at a time): 24,544 cycles, 301.143 µs.
- **4.9× faster** than the fastest software without tables, which folds both CRCs: 28,630 cycles, 351.345 µs.

Cycles include an empty call of 34. Both sides are in [`examples/server/`](examples/server/). Earlier versions of this page showed 5.6×. That comparison used software that was not the fastest one we know; the erratum is on the [extension page](https://extensilica.com/package/xcrcind).

Inside the same SoC, Xcrcind adds **542 LUT4 and 67 flip-flops**, no block RAM or multiplier. Median Fmax goes from 81.39 to 79.87 MHz, inside the spread between seeds.

## What is in the package

| Path | Content |
| --- | --- |
| `docs/spec.md` | Encoding, semantics, CRC parameters, usage, verification |
| `docs/benchmarks.md` | Cycle counts measured on the NEORV32 in simulation |
| `docs/comparison.md` | Xcrcind vs. Zbc (carry-less multiply) and software CRCs: speed and area |
| `docs/synthesis.md` | Cost inside the full NEORV32 on an ECP5 (with vs. without Xcrcind) |
| `paper/` | Raw simulation and synthesis outputs and the scripts behind every table and figure of the preprint |
| `fpga/ecp5-compare/` | Script and SoC wrapper to reproduce the synthesis comparison |
| `opcodes.json` | Machine-readable instruction list |
| `sw/xcrcind.h` | C intrinsics (`.insn`, stock GCC/Clang) + buffer helpers + bit-exact software model |
| `rtl/neorv32_cpu_alu_cfu.vhd` | VHDL implementation as a drop-in NEORV32 Custom Functions Unit |
| `rtl/tb/` | GHDL unit testbench and generated vectors |
| `examples/demo.c` | Modbus RTU frame + CRC-32 demo (host or RISC-V) |
| `examples/neorv32/` | Self-test and benchmark firmware for the NEORV32 |
| `tests/` | Golden model (`xcrcind_ref.py`), vectors, test runner |

## Run and test

```bash
xsil run .     # builds examples/demo.c against the software model and runs it
xsil test .    # golden model, C model, demo output, and the GHDL testbench if ghdl is installed
```

Without the CLI: `sh sim/run.sh` and `sh tests/run.sh`.

## Use it on the NEORV32

1. Copy `rtl/neorv32_cpu_alu_cfu.vhd` over `rtl/core/neorv32_cpu_alu_cfu.vhd` in your NEORV32 tree.
2. Set `RISCV_ISA_Xcfu => true` on the processor.
3. Include `sw/xcrcind.h` in your firmware and call `xcrc_modbus()` / `xcrc32()`.

Reserved encodings raise the illegal-instruction exception only after the NEORV32 CFU timeout (about 512 cycles), not at decode; see `docs/spec.md` 6.1.

## Status

| Target | Status |
| --- | --- |
| NEORV32 RTL (VHDL) | working, verified in GHDL (unit and full system) |
| C intrinsics + software model | working |
| Spike model | planned |
| binutils / LLVM mnemonics | planned (`.insn` works today) |
