> Medições históricas do SoC anterior; os números atuais estão no README e na página da extensão.
>
> Historical measurements of the previous SoC; the current numbers are in the README and on the extension page.

# Xcrcind vs. Zbc and software CRCs on the NEORV32

On the same NEORV32, Xcrcind computes CRC-32 and CRC-16/MODBUS about **5× faster than the ratified Zbc extension** (carry-less multiply) and 4.5 to 7× faster than the best software, for 518 LUT4. NEORV32's own Zbc is smaller (225 LUT4) because its multiplier is iterative; a reference fully combinational single-cycle carry-less multiplier alone takes 908 LUT4.

## Speed (1024-byte buffer, cycles)

Configuration close to the reference SoC: single core, no instruction or data cache, internal memories.

| Method | Extra memory | CRC-32 | CRC-16/MODBUS | Cycles per byte (CRC-32 / CRC-16) |
| --- | --- | --- | --- | --- |
| Bitwise software | 0 | 194,594 | 173,091 | 190.0 / 169.0 |
| Table-driven software | 1 KB / 512 B | 35,897 | 35,874 | 35.1 / 35.0 |
| Slicing-by-4 software | 4 KB | 22,105 | — | 21.6 / — |
| Zbc (`clmul` + `clmulr`, Barrett reduction) | 0 | 24,925 | 25,697 | 24.3 / 25.1 |
| **Xcrcind** | 0 | **4,961** | **4,965** | **4.8 / 4.8** |

- Xcrcind against Zbc: 5.0× (CRC-32) and 5.2× (CRC-16/MODBUS).
- Against the best software: 4.5× over slicing-by-4 (which needs 4 KB of tables) and 7.2× over a single table.
- With the testbench's default configuration (two cores, instruction and data caches) the picture is the same: Xcrcind 4,806 / 4,878 cycles, Zbc 25,442 / 26,148, table 36,172 / 35,369. Slicing-by-4 falls to 35,583 cycles there, because its 4 KB of tables do not fit the 1 KB data cache.
- All methods produced identical CRCs; the firmware passed 513 of 513 checks in both configurations. Runs are deterministic: repeating a simulation gives the same cycle counts.

The Zbc routine processes one 32-bit word with `s = crc ^ w; q = s ^ (clmul(s, K) << 1); crc = clmulr(q, Pr)` (CRC-16 adds a final shift by 16), with K = 0xFB808B20 for CRC-32 (the same constant the Linux kernel uses) and K = 0xE7FFDFFF for CRC-16/MODBUS. The derivation was checked on 20,000 random inputs against the bitwise model. Source: `examples/neorv32/main.c`.

## Area (full NEORV32 SoC on an LFE5U-45F)

| Variant | LUT4 | Flip-flops | Added LUT4 / FF vs. no extension | Fmax, seeds 1 / 2 / 3 |
| --- | --- | --- | --- | --- |
| No extension | 3,892 | 1,853 | — | 74.8 / 76.6 / 83.2 MHz |
| Zbc (NEORV32, iterative multiplier) | 4,117 | 2,023 | +225 / +170 | 72.2 / 75.2 / 78.9 MHz |
| **Xcrcind** | 4,410 | 1,920 | **+518 / +67** | 82.8 / 83.3 / 82.5 MHz |

As a reference point for a faster Zbc, a fully combinational single-cycle 32×32 carry-less multiplier alone (`fpga/ecp5-compare/clmul_par.v`, registered inputs and outputs) synthesizes to 908 LUT4 and 98 flip-flops, 1.7× the LUT4 of the whole Xcrcind unit (540 LUT4 when synthesized alone), and the Zbc routine still needs four instructions per word instead of one. This is one design point, not a lower bound: partially iterative or pipelined multipliers can trade area for latency between NEORV32's unit and this one.

## What this supports, and what it does not

- **Supported:** for CRC-16/MODBUS and CRC-32 on a small RISC-V core, Xcrcind is about 5× faster than Zbc on the same core and needs no tables. No ratified RISC-V extension provides a CRC-16 instruction.
- **Not supported:** that Zbc is larger. On the NEORV32, Zbc costs fewer LUTs than Xcrcind; it is slower, not bigger. Faster Zbc implementations would be larger; the reference single-cycle multiplier alone is 1.7× the Xcrcind unit.
- **Trade-off:** Zbc handles any polynomial and also serves cryptography (GCM, for example). Xcrcind handles only the two reflected polynomials 0x8005 and 0x04C11DB7, which cover CRC-16/MODBUS, CRC-16/ARC and the Ethernet/zlib CRC-32.

## What it means for field devices

Derived from the cycles per byte above (no-cache configuration):

| Scenario | Bitwise | Table | Zbc | Xcrcind |
| --- | --- | --- | --- | --- |
| CPU spent on CRC, 4 MHz core receiving Modbus RTU continuously at 115,200 bit/s (11-bit characters, 10,473 bytes/s; analytical bound, no idle time) | 44.3 % | 9.2 % | 6.6 % | **1.3 %** |
| Checking a 1 MiB firmware image with CRC-32 at 50 MHz | 3.99 s | 0.74 s | 0.51 s | **0.10 s** |

## Setup

NEORV32 v1.13.7.6 simulation testbench, GHDL 4.1.0, 100 MHz clock (cycle counts do not depend on it), firmware `examples/neorv32/main.c` built with GCC 13.2.0 at `-O2`, `-march=rv32imc_zicsr_zifencei` (Zbc instructions through `.option arch, +zbc`). Single-core no-cache runs set `DUAL_CORE_EN`, `ICACHE_EN` and `DCACHE_EN` to false in the testbench. Synthesis as in `docs/synthesis.md` (Yosys 0.70, nextpnr-ecp5 0.11.1, LFE5U-45F, CABGA381, speed grade 6).
