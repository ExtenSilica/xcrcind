/* SPDX-License-Identifier: Apache-2.0
 *
 * Host test suite for sw/xcrcind.h (software model, -DXCRCIND_SOFT).
 *  1. every golden vector from tests/xcrcind_ref.py
 *  2. published check values
 *  3. buffer helpers vs. independent table-driven CRCs, all alignments/lengths
 *
 * Build: cc -O2 -Wall -Wextra -DXCRCIND_SOFT -o test_host sw/test_host.c
 */
#include <stdio.h>
#include <string.h>
#include "xcrcind.h"
#include "xcrcind_vectors.h"

static unsigned checks, errors;

static void expect(const char *what, uint32_t got, uint32_t want) {
  checks++;
  if (got != want) {
    errors++;
    printf("FAIL %s: got 0x%08X expected 0x%08X\n", what, (unsigned)got, (unsigned)want);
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

/* Independent references: classic 256-entry lookup tables. */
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

static uint32_t ref_crc32(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  while (n--) c = t32[(c ^ *p++) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

static uint16_t ref_modbus(const uint8_t *p, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) c = (uint16_t)(t16[(c ^ *p++) & 0xFF] ^ (c >> 8));
  return c;
}

int main(void) {
  char label[64];

  for (unsigned i = 0; i < XCRCIND_NUM_VECTORS; i++) {
    const xcrcind_vec_t *v = &xcrcind_vectors[i];
    snprintf(label, sizeof label, "vector %u (funct3=%u)", i, (unsigned)v->funct3);
    expect(label, run_insn(v->funct3, v->rs1, v->rs2), v->rd);
  }

  static const uint8_t check[] = "123456789";
  static const uint8_t frame[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x0A};
  expect("CRC-32 check value", xcrc32(check, 9), 0xCBF43926u);
  expect("CRC-16/MODBUS check value", xcrc_modbus(check, 9), 0x4B37u);
  expect("Modbus frame 01 03 00 00 00 0A", xcrc_modbus(frame, sizeof frame), 0xCDC5u);

  make_tables();
  static uint8_t buf[512 + 4];
  uint32_t s = 0x12345678u;
  for (size_t i = 0; i < sizeof buf; i++) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; buf[i] = (uint8_t)s; }
  for (unsigned off = 0; off < 4; off++) {
    for (size_t len = 0; len <= 512; len += (len < 40) ? 1 : 37) {
      snprintf(label, sizeof label, "crc32 off=%u len=%u", off, (unsigned)len);
      expect(label, xcrc32(buf + off, len), ref_crc32(buf + off, len));
      snprintf(label, sizeof label, "modbus off=%u len=%u", off, (unsigned)len);
      expect(label, xcrc_modbus(buf + off, len), ref_modbus(buf + off, len));
    }
  }

  printf("%s: %u checks, %u errors\n", errors ? "FAIL" : "PASS", checks, errors);
  return errors ? 1 : 0;
}
