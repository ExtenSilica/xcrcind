/* SPDX-License-Identifier: Apache-2.0
 *
 * Xcrcind on the NEORV32: self-test + benchmark.
 *  1. golden vectors and check values through the real instructions
 *  2. buffer helpers vs. a table-driven software CRC (all alignments)
 *  3. reserved encoding (funct3 = 011) must raise an illegal-instruction trap
 *  4. cycle counts: bitwise software, 1 KB lookup table, slicing-by-4 (4 KB),
 *     Zbc carry-less multiply (if the core has Zbc) and Xcrcind
 *
 * Requires the NEORV32 with RISCV_ISA_Xcfu = true and rtl/neorv32_cpu_alu_cfu.vhd
 * from this package in place of the stock CFU. Build with the NEORV32 makefile
 * (see examples/neorv32/Makefile). Define SIM to print through the simulator.
 */
#include <neorv32.h>
#include "../../sw/xcrcind.h"
#include "../../sw/xcrcind_vectors.h"
#include "crc32_slice4.h"

#define BAUD_RATE 19200
#define BENCH_LEN 1024

static unsigned checks, errors;
static volatile unsigned illegal_traps;

static void expect(const char *what, uint32_t got, uint32_t want) {
  checks++;
  if (got != want) {
    errors++;
    neorv32_uart0_printf("FAIL %s: got 0x%x expected 0x%x\n", what, got, want);
  }
}

static uint32_t run_insn(unsigned funct3, uint32_t rs1, uint32_t rs2) {
  switch (funct3) {
    case XCRCIND_F3_CRC16M_B: return xcrc16m_b(rs1, rs2);
    case XCRCIND_F3_CRC16M_H: return xcrc16m_h(rs1, rs2);
    case XCRCIND_F3_CRC16M_W: return xcrc16m_w(rs1, rs2);
    case XCRCIND_F3_CRC32_B:  return xcrc32_b(rs1, rs2);
    case XCRCIND_F3_CRC32_H:  return xcrc32_h(rs1, rs2);
    case XCRCIND_F3_CRC32_W:  return xcrc32_w(rs1, rs2);
    default: return 0xDEADBEEFu;
  }
}

/* ---- software baselines ---- */
static uint32_t t32[256];
static uint16_t t16[256];

static void make_tables(void) {
  for (uint32_t i = 0; i < 256; i++) {
    uint32_t c = i, d = i;
    for (int k = 0; k < 8; k++) {
      c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
      d = (d & 1) ? (d >> 1) ^ 0xA001u : d >> 1;
    }
    t32[i] = c;
    t16[i] = (uint16_t)d;
  }
}

static uint32_t sw_crc32_table(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  while (n--) c = t32[(c ^ *p++) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

static uint16_t sw_modbus_table(const uint8_t *p, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) c = (uint16_t)(t16[(c ^ *p++) & 0xFF] ^ (c >> 8));
  return c;
}

static uint32_t sw_crc32_bitwise(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  while (n--) {
    c ^= *p++;
    for (int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
  }
  return c ^ 0xFFFFFFFFu;
}

static uint16_t sw_modbus_bitwise(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFF;
  while (n--) {
    c ^= *p++;
    for (int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0xA001u : c >> 1;
  }
  return (uint16_t)c;
}

/* ---- slicing-by-4 CRC-32 (tables in ROM) ---- */
static uint32_t sw_crc32_slice4(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  while (n && ((uintptr_t)p & 3u)) { c = crc32_slice4[0][(c ^ *p++) & 0xFF] ^ (c >> 8); n--; }
  while (n >= 4) {
    c ^= *(const xcrcind_word_t *)p; p += 4; n -= 4;
    c = crc32_slice4[3][c & 0xFF] ^ crc32_slice4[2][(c >> 8) & 0xFF] ^
        crc32_slice4[1][(c >> 16) & 0xFF] ^ crc32_slice4[0][c >> 24];
  }
  while (n--) c = crc32_slice4[0][(c ^ *p++) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

/* ---- Zbc (ratified carry-less multiply) with Barrett reduction ----
 * Per 32-bit word: s = crc ^ w; q = s ^ (clmul(s, K) << 1); crc = clmulr(q, Pr)
 * (CRC-16 additionally shifts right by 16). K = bit-reversed low word of
 * floor(x^64 / P) for CRC-32 and of floor(x^48 / P) for CRC-16. */
static inline uint32_t zbc_clmul(uint32_t a, uint32_t b) {
  uint32_t r;
  __asm__(".option push\n.option arch, +zbc\nclmul %0, %1, %2\n.option pop" : "=r"(r) : "r"(a), "r"(b));
  return r;
}
static inline uint32_t zbc_clmulr(uint32_t a, uint32_t b) {
  uint32_t r;
  __asm__(".option push\n.option arch, +zbc\nclmulr %0, %1, %2\n.option pop" : "=r"(r) : "r"(a), "r"(b));
  return r;
}

static uint32_t zbc_crc32(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  while (n && ((uintptr_t)p & 3u)) { c = t32[(c ^ *p++) & 0xFF] ^ (c >> 8); n--; }
  while (n >= 4) {
    uint32_t s = c ^ *(const xcrcind_word_t *)p; p += 4; n -= 4;
    uint32_t q = s ^ (zbc_clmul(s, 0xFB808B20u) << 1);
    c = zbc_clmulr(q, 0xEDB88320u);
  }
  while (n--) c = t32[(c ^ *p++) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

static uint16_t zbc_modbus(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFF;
  while (n && ((uintptr_t)p & 3u)) { c = t16[(c ^ *p++) & 0xFF] ^ (c >> 8); n--; }
  while (n >= 4) {
    uint32_t s = c ^ *(const xcrcind_word_t *)p; p += 4; n -= 4;
    uint32_t q = s ^ (zbc_clmul(s, 0xE7FFDFFFu) << 1);
    c = zbc_clmulr(q, 0xA0010000u) >> 16;
  }
  while (n--) c = t16[(c ^ *p++) & 0xFF] ^ (c >> 8);
  return (uint16_t)c;
}

static void illegal_handler(void) { illegal_traps++; } /* RTE skips the instruction */

static uint8_t buf[BENCH_LEN + 4] __attribute__((aligned(4)));

#define TIME(var, expr) do { uint32_t t0 = (uint32_t)neorv32_cpu_get_cycle(); \
  var = (expr); var##_cyc = (uint32_t)neorv32_cpu_get_cycle() - t0; } while (0)

int main(void) {
  neorv32_rte_setup();
  neorv32_uart0_setup(BAUD_RATE, 0, 0);
#ifdef SIM
  NEORV32_UART0->CTRL |= (1u << UART_CTRL_TX_SIM_EN); /* instant output in simulation */
#endif
  neorv32_uart0_printf("\nXcrcind on NEORV32\n");

  if ((neorv32_cpu_csr_read(CSR_MXISA) & (1u << CSR_MXISA_XCFU)) == 0) {
    neorv32_uart0_printf("ERROR: CFU (Xcfu) not implemented\n");
    return 1;
  }

  const int has_zbc = (neorv32_cpu_csr_read(CSR_MXISAH) >> CSR_MXISAH_ZBC) & 1;

  /* 1. golden vectors + check values */
  for (unsigned i = 0; i < XCRCIND_NUM_VECTORS; i++) {
    const xcrcind_vec_t *v = &xcrcind_vectors[i];
    expect("vector", run_insn(v->funct3, v->rs1, v->rs2), v->rd);
  }
  static const uint8_t check[] = "123456789";
  expect("CRC-32 check", xcrc32(check, 9), 0xCBF43926u);
  expect("CRC-16/MODBUS check", xcrc_modbus(check, 9), 0x4B37u);

  /* 2. buffer helpers vs table-driven software, every alignment */
  make_tables();
  uint32_t s = 0x12345678u;
  for (size_t i = 0; i < sizeof buf; i++) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; buf[i] = (uint8_t)s; }
  for (unsigned off = 0; off < 4; off++) {
    for (size_t len = 0; len <= 64; len += 3) {
      expect("crc32 buffer", xcrc32(buf + off, len), sw_crc32_table(buf + off, len));
      expect("modbus buffer", xcrc_modbus(buf + off, len), sw_modbus_table(buf + off, len));
      expect("slice4 buffer", sw_crc32_slice4(buf + off, len), sw_crc32_table(buf + off, len));
      if (has_zbc) {
        expect("zbc crc32 buffer", zbc_crc32(buf + off, len), sw_crc32_table(buf + off, len));
        expect("zbc modbus buffer", zbc_modbus(buf + off, len), sw_modbus_table(buf + off, len));
      }
    }
  }

  /* 3. reserved encoding must trap */
  neorv32_rte_handler_install(TRAP_CODE_I_ILLEGAL, illegal_handler);
  /* Timing: the reserved Xcrcind encoding traps only after the CFU timeout, a
   * 32-bit word with the reserved major opcode 1111111 traps at decode. Each is
   * run 3 times; the last (warm-cache) run is reported. The trap handler time is
   * in both numbers, so their difference is the CFU timeout. */
  uint32_t dummy = 0, t0, cyc_reserved = 0, cyc_decode = 0;
  for (int i = 0; i < 3; i++) {
    t0 = (uint32_t)neorv32_cpu_get_cycle();
    __asm__ volatile (".insn r 0x0B, 3, 0, %0, %1, %2" : "=r"(dummy) : "r"(1), "r"(2));
    cyc_reserved = (uint32_t)neorv32_cpu_get_cycle() - t0;
  }
  (void)dummy;
  expect("reserved funct3=011 traps", illegal_traps, 3);
  for (int i = 0; i < 3; i++) {
    t0 = (uint32_t)neorv32_cpu_get_cycle();
    __asm__ volatile (".word 0x0000007F");
    cyc_decode = (uint32_t)neorv32_cpu_get_cycle() - t0;
  }
  expect("decode-time illegal traps", illegal_traps, 6);
  neorv32_uart0_printf("Illegal-instruction trap (warm): reserved Xcrcind encoding %u cycles, "
                       "decode-time illegal %u cycles, difference %u cycles\n",
                       cyc_reserved, cyc_decode, cyc_reserved - cyc_decode);

  neorv32_uart0_printf("Self-test: %u checks, %u errors\n", checks, errors);

  /* 4. benchmark over BENCH_LEN bytes (one "BENCH <crc> <method> <cycles>" line each) */
  uint32_t ref, r, r_cyc;
  neorv32_uart0_printf("Benchmark, %u bytes, cycles (Zbc %s):\n", BENCH_LEN, has_zbc ? "present" : "absent");
  ref = sw_crc32_table(buf, BENCH_LEN);
  TIME(r, sw_crc32_bitwise(buf, BENCH_LEN)); expect("bench crc32 bitwise", r, ref);
  neorv32_uart0_printf("BENCH crc32 bitwise %u\n", r_cyc);
  TIME(r, sw_crc32_table(buf, BENCH_LEN));   expect("bench crc32 table", r, ref);
  neorv32_uart0_printf("BENCH crc32 table %u\n", r_cyc);
  TIME(r, sw_crc32_slice4(buf, BENCH_LEN));  expect("bench crc32 slice4", r, ref);
  neorv32_uart0_printf("BENCH crc32 slice4 %u\n", r_cyc);
  if (has_zbc) {
    TIME(r, zbc_crc32(buf, BENCH_LEN));      expect("bench crc32 zbc", r, ref);
    neorv32_uart0_printf("BENCH crc32 zbc %u\n", r_cyc);
  }
  TIME(r, xcrc32(buf, BENCH_LEN));           expect("bench crc32 xcrcind", r, ref);
  neorv32_uart0_printf("BENCH crc32 xcrcind %u\n", r_cyc);

  ref = sw_modbus_table(buf, BENCH_LEN);
  TIME(r, sw_modbus_bitwise(buf, BENCH_LEN)); expect("bench modbus bitwise", r, ref);
  neorv32_uart0_printf("BENCH modbus bitwise %u\n", r_cyc);
  TIME(r, sw_modbus_table(buf, BENCH_LEN));   expect("bench modbus table", r, ref);
  neorv32_uart0_printf("BENCH modbus table %u\n", r_cyc);
  if (has_zbc) {
    TIME(r, zbc_modbus(buf, BENCH_LEN));      expect("bench modbus zbc", r, ref);
    neorv32_uart0_printf("BENCH modbus zbc %u\n", r_cyc);
  }
  TIME(r, xcrc_modbus(buf, BENCH_LEN));       expect("bench modbus xcrcind", r, ref);
  neorv32_uart0_printf("BENCH modbus xcrcind %u\n", r_cyc);

  neorv32_uart0_printf("XCRCIND NEORV32 TEST: %s (%u checks, %u errors)\n",
                       errors ? "FAIL" : "PASS", checks, errors);
  return errors ? 1 : 0;
}
