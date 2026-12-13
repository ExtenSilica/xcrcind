# xcrcind — overview

Xcrcind accelerates the two CRCs that small industrial controllers compute all the time: CRC-16/MODBUS for Modbus RTU frames and CRC-32 for Ethernet, zlib and firmware images. Six R-type instructions in CUSTOM-0 update a CRC state with 1, 2 or 4 bytes; software keeps control of the initial value and final XOR.

- ISA family: RV32I or later; no other extension required.
- Programmer's model: no new registers or CSRs; reserved encodings raise an illegal-instruction exception (on the NEORV32 only after the CFU timeout of about 512 cycles; see `docs/spec.md` 6.1).
- Instructions: see `opcodes.json` and `docs/spec.md`.
- Targets: NEORV32 Custom Functions Unit (VHDL, working); Spike, binutils and LLVM planned.
- Compatibility: uses CUSTOM-0 with `funct7 = 0`; relocate if your core already uses that space.
