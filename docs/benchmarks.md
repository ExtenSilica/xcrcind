> Medições históricas do SoC anterior; os números atuais estão no README e na página da extensão.
>
> Historical measurements of the previous SoC; the current numbers are in the README and on the extension page.

# Xcrcind benchmarks on the NEORV32

Xcrcind computes a CRC over 1 KB in under 5 cycles per byte: 7.2× faster than a lookup table, 5× faster than the ratified Zbc extension, and with no table in memory.

Single core, no caches, internal memories (closest to the reference SoC), 1024-byte buffer:

| CRC | Bitwise | Table (1 KB / 512 B) | Slicing-by-4 (4 KB) | Zbc | Xcrcind |
| --- | --- | --- | --- | --- | --- |
| CRC-32 | 194,594 cycles | 35,897 cycles | 22,105 cycles | 24,925 cycles | **4,961 cycles** |
| CRC-16/MODBUS | 173,091 cycles | 35,874 cycles | — | 25,697 cycles | **4,965 cycles** |

All versions produced identical results; the firmware passed 513 of 513 checks, including the illegal-instruction trap for a reserved encoding. The same run measured that trap: 995 cycles against 483 cycles for an instruction rejected at decode, both including the trap handler; the 512-cycle difference is the NEORV32 CFU timeout (`docs/spec.md` 6.1).

Setup, the default testbench configuration (two cores, caches) and the area comparison: `docs/comparison.md`.

Numbers depend on the memory system. With code running from external SRAM, every loop gets slower; table-driven versions also pay for table reads. Measure on your target with `examples/neorv32/`.
