> Medições históricas do SoC anterior; os números atuais estão no README e na página da extensão.
>
> Historical measurements of the previous SoC; the current numbers are in the README and on the extension page.

# Xcrcind inside the full NEORV32 on a Lattice ECP5

Adding Xcrcind to a complete NEORV32 SoC costs 518 LUT4 (+13 %) and 67 flip-flops (+4 %), and uses no block RAM or DSP. Across three place-and-route seeds it never became the critical path, which stays in the CPU's multiplier.

| Variant | LUT4 | Flip-flops | EBR (DP16KD) | DSP (MULT18X18D) | Fmax after routing, seeds 1 / 2 / 3 |
| --- | --- | --- | --- | --- | --- |
| No CFU (`RISCV_ISA_Xcfu = false`) | 3,892 | 1,853 | 14 | 4 | 74.8 / 76.6 / 83.2 MHz |
| NEORV32's example CFU | 4,261 | 2,145 | 14 | 4 | 76.5 / 77.2 / 79.3 MHz |
| **Xcrcind CFU** | **4,410** | **1,920** | 14 | 4 | **82.8 / 83.3 / 82.5 MHz** |
| Zbc instead of a CFU (`RISCV_ISA_Zbc = true`) | 4,117 | 2,023 | 14 | 4 | 72.2 / 75.2 / 78.9 MHz |

- The Zbc row is the ratified alternative; its speed is compared in `docs/comparison.md`.
- Cost of Xcrcind against no CFU: +518 LUT4, +67 flip-flops, 0 EBR, 0 DSP. That matches the 540 LUT4 of the CFU synthesized alone.
- The whole Xcrcind SoC fills 13 % of the logic of an LFE5U-45F (5,752 of 43,848 slices' LUT/carry cells after packing).
- Across three place-and-route seeds, the critical path of the Xcrcind SoC runs through the M-extension multiplier (DSP blocks), not through the CFU, and every run exceeds the 50 MHz target of the reference architecture. No timing degradation attributable to the CFU was observed in this configuration; three seeds on one device do not rule out a penalty elsewhere.

## SoC configuration (identical in all variants)

RV32IMC + Zicntr, `CPU_FAST_MUL_EN` and `CPU_FAST_SHIFT_EN` on, no caches, 16 KB IMEM, 8 KB DMEM, bootloader, CLINT, UART0 and UART1 (32-entry FIFOs), 16 GPIO in / 16 out, SPI, WDT. Only the `RISCV_ISA_Xcfu` and `RISCV_ISA_Zbc` generics and the CFU file change. The wrapper is `fpga/ecp5-compare/soc_wrapper.vhd.in`.

## Flow and tools

1. GHDL 4.1.0 converts the VHDL SoC to Verilog (NEORV32's `rtl/verilog` flow, NEORV32 v1.13.7.6).
2. Yosys 0.70 `synth_ecp5` maps it to ECP5 cells (the table counts are from its `stat`).
3. nextpnr-ecp5 0.11.1 places and routes it on an LFE5U-45F, CABGA381, speed grade 6, timing target 100 MHz, seeds 1 to 3.

No board, pin constraints or FPGA hardware are involved: I/O pins are placed automatically, so the numbers show the cost of the logic, not of a finished board design. Power cannot be measured this way.

Reproduce on any Linux machine with GHDL, Yosys and nextpnr-ecp5 (or the YoWASP packages from PyPI):

```sh
sh fpga/ecp5-compare/compare.sh /path/to/neorv32 results/
```
