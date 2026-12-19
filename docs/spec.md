> Medições históricas do SoC anterior; os números atuais estão no README e na página da extensão.
>
> Historical measurements of the previous SoC; the current numbers are in the README and on the extension page.

# Xcrcind — CRC instructions for industrial protocols

**Version:** 0.1.0 · **Status:** custom (non-standard) extension · **Base ISA:** RV32I or later · **License:** Apache-2.0

Xcrcind adds six R-type instructions that update a CRC-16/MODBUS or CRC-32 state with 1, 2 or 4 bytes per instruction. It targets small embedded RISC-V cores that speak Modbus RTU or Ethernet, or check firmware images, where a software CRC costs tens of cycles per byte.

## 1. Programmer's model

- No new architectural state: no registers, no CSRs, no traps besides the illegal-instruction exception for reserved encodings.
- Every instruction is a pure function `rd = f(rs1, rs2)`. `rs1` holds the running CRC state, `rs2` holds the data.
- The instructions operate on the **raw** CRC register. Software applies the initial value and the final XOR (section 4), so one instruction set covers several CRC variants that share a polynomial.

## 2. Encoding

All instructions use the R-type format in the CUSTOM-0 major opcode, with `funct7 = 0000000`.

```
 31        25 24   20 19   15 14  12 11    7 6       0
+------------+-------+-------+------+-------+---------+
|  0000000   |  rs2  |  rs1  |funct3|  rd   | 0001011 |
+------------+-------+-------+------+-------+---------+
```

| Mnemonic | funct3 | Bytes from rs2 | Result |
| --- | --- | --- | --- |
| `crc16m.b rd, rs1, rs2` | 000 | rs2[7:0] | 16-bit, zero-extended |
| `crc16m.h rd, rs1, rs2` | 001 | rs2[7:0], rs2[15:8] | 16-bit, zero-extended |
| `crc16m.w rd, rs1, rs2` | 010 | rs2[7:0], rs2[15:8], rs2[23:16], rs2[31:24] | 16-bit, zero-extended |
| `crc32.b rd, rs1, rs2` | 100 | rs2[7:0] | 32-bit |
| `crc32.h rd, rs1, rs2` | 101 | rs2[7:0], rs2[15:8] | 32-bit |
| `crc32.w rd, rs1, rs2` | 110 | all 4 bytes, least significant first | 32-bit |
| *reserved* | 011, 111 | — | illegal instruction (see 6.1) |

Any other `funct7` value in CUSTOM-0 is reserved for future versions and raises an illegal-instruction exception.

Bytes are consumed least significant first, which is memory order on little-endian RISC-V: loading a word with `lw` and feeding it to `crc32.w` processes the four bytes in the order they sit in memory.

## 3. Semantics

```
byte_step(crc, b, poly):            # reflected (LSB-first) CRC, one byte
    crc = crc XOR b
    repeat 8 times:
        crc = (crc >> 1) XOR poly   if crc[0] == 1
        crc = (crc >> 1)            otherwise
    return crc

crc16m.{b,h,w}: crc = rs1[15:0];  for each byte b of rs2 (n = 1, 2, 4): crc = byte_step(crc, b, 0xA001)
                rd  = zero_extend(crc)          # rs1[31:16] and unused rs2 bytes are ignored
crc32.{b,h,w}:  crc = rs1;        for each byte b of rs2 (n = 1, 2, 4): crc = byte_step(crc, b, 0xEDB88320)
                rd  = crc
```

The executable reference is `tests/xcrcind_ref.py`; the C model is `xcrcind_soft_exec()` in `sw/xcrcind.h`.

## 4. CRC parameters

| CRC | Polynomial (normal / reflected) | Init | Final XOR | Check ("123456789") | Used by |
| --- | --- | --- | --- | --- | --- |
| CRC-16/MODBUS | 0x8005 / 0xA001 | 0xFFFF | 0x0000 | 0x4B37 | Modbus RTU; result sent low byte first |
| CRC-32 (ISO-HDLC) | 0x04C11DB7 / 0xEDB88320 | 0xFFFFFFFF | 0xFFFFFFFF | 0xCBF43926 | Ethernet FCS, zlib, gzip, PNG |

Other CRCs with the same reflected polynomial (CRC-16/ARC with init 0x0000, CRC-32/JAMCRC without final XOR) only change the software init and final XOR.

## 5. Usage

Assembly (GNU as / LLVM, no custom assembler needed):

```asm
    li    a0, -1                      # CRC-32 init
    lw    a1, 0(a2)                   # 4 data bytes
    .insn r 0x0B, 6, 0, a0, a0, a1    # crc32.w a0, a0, a1
    not   a0, a0                      # final XOR
```

C (`sw/xcrcind.h`):

```c
uint16_t crc = xcrc_modbus(frame, len);    /* Modbus RTU frame check   */
uint32_t fcs = xcrc32(packet, len);        /* Ethernet / zlib CRC-32   */
uint32_t s   = xcrc32_w(s, word);          /* single instruction       */
```

The buffer helpers step byte-wise to 4-byte alignment, then issue one `.w` instruction per word, then finish with `.h` and `.b`.

## 6. Reference implementation

`rtl/neorv32_cpu_alu_cfu.vhd` implements Xcrcind as a drop-in Custom Functions Unit for the [NEORV32](https://github.com/stnolting/neorv32) processor (tested with v1.13.7.6):

- Latency: 1 cycle after issue (result registered).
- Datapath: pure XOR network, both CRCs computed in parallel and selected by `funct3`.
- Size on Lattice ECP5 (Yosys `synth_ecp5`, CFU alone): 540 LUT4 + 33 flip-flops.
- Out-of-context timing on LFE5U-25F speed grade 6 (nextpnr-ecp5, inputs registered): 107 MHz.
- Inside a full NEORV32 SoC on an LFE5U-45F: +518 LUT4, +67 flip-flops, no EBR or DSP, the CFU did not become the critical path in three place-and-route seeds; see `docs/synthesis.md`.

### 6.1 Reserved encodings on the NEORV32: exception by timeout

The NEORV32 CFU interface has no "reject" signal. For a reserved encoding the Xcrcind CFU simply never asserts `valid_o`, and the CPU's instruction execution monitor aborts the instruction once its cycle counter reaches 2^`alu_cp_tmo_c` (`alu_cp_tmo_c = 9` in `neorv32_package.vhd` of v1.13.7.6, i.e. 512 cycles). Only then does the CPU raise the illegal-instruction exception (`mcause` = 2), with `mepc` pointing at the instruction and `rd` unchanged.

- The architectural outcome is the one this spec requires: an illegal-instruction exception.
- The cost is not: the core stalls for about 512 cycles first, instead of trapping at decode. Measured on the NEORV32 testbench (`examples/neorv32`, single core, no caches): 995 cycles for a reserved Xcrcind encoding against 483 cycles for an instruction rejected at decode, both including the trap handler, a difference of 512 cycles.
- Do not probe for Xcrcind by executing an instruction and catching the trap. Establish its availability from the known platform configuration: the CFU bit in the `mxisa` CSR only shows that some CFU exists, not that it implements Xcrcind.
- Other implementations may reject reserved encodings at decode time; software must not depend on the delay.

## 7. Verification

| Level | What runs | Result |
| --- | --- | --- |
| Golden model | `tests/xcrcind_ref.py --check`: CRC-32 vs Python `zlib`, CRC-16/MODBUS vs check value and a published Modbus frame | pass |
| C model | `sw/test_host.c`: 60 golden vectors, check values, buffer helpers vs table-driven CRCs at every alignment | 487 checks pass |
| RTL unit | `rtl/tb/xcrcind_cfu_tb.vhd` (GHDL): 60 vectors, chained check values, 4 reserved encodings must never complete | 66 checks pass |
| Full system | `examples/neorv32/main.c` on the NEORV32 testbench (GHDL): real instructions, buffer helpers, illegal-instruction trap, benchmark | 513 checks pass; cycles in `docs/benchmarks.md` and `docs/comparison.md` |

## 8. Compatibility and alternatives

- Xcrcind occupies CUSTOM-0 with `funct7 = 0`. Cores that already use that space must relocate it; the `funct7` field leaves room for 127 other instruction groups.
- The standard Zbc extension (`clmul`, `clmulh`) can also accelerate CRCs through carry-less multiplication and Barrett reduction. That works for any polynomial but needs several instructions per word and a multiplier. Xcrcind trades generality for one instruction per word and a few hundred LUTs.
- Software falls back to `xcrcind_soft_exec()` (define `XCRCIND_SOFT`) on cores without the extension.
