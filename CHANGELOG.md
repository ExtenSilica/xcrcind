# Changelog

All notable changes to this package are documented here.
The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/).

## [0.1.0] — Initial release

### Added
- Specification of six instructions: `crc16m.b/.h/.w` and `crc32.b/.h/.w` (CUSTOM-0, funct7 = 0).
- VHDL implementation as a drop-in NEORV32 Custom Functions Unit, with GHDL unit testbench.
- C header with `.insn` intrinsics, buffer helpers and a bit-exact software model.
- Python golden model and generated test vectors.
- NEORV32 self-test and benchmark firmware; host demo for `xsil run`.
- Full Apache-2.0 text in `LICENSE`; copyright notice in `NOTICE`.
- `tests/run.sh` reports PASS, FAIL or SKIPPED per stage and ends with `RESULT: PASS`, `RESULT: PARTIAL PASS` or `RESULT: FAIL` (`XCRCIND_STRICT=1` makes a partial run exit with code 2).
- Documentation of the NEORV32 behaviour for reserved encodings: illegal-instruction exception after the CFU timeout (about 512 cycles), measured by the NEORV32 firmware.
- Comparison against the ratified Zbc extension and slicing-by-4 software (`docs/comparison.md`), with the Zbc CRC routines in the NEORV32 firmware.
- Raw data and scripts behind the preprint (`paper/`).
- Synthesis comparison of the full NEORV32 with and without Xcrcind on an ECP5 (`docs/synthesis.md`, `fpga/ecp5-compare/`).
