/* SPDX-License-Identifier: Apache-2.0
 *
 * xcrcind.h -- C interface for the Xcrcind RISC-V extension
 * (CRC-16/MODBUS and CRC-32 instructions for industrial protocols).
 *
 * Instruction intrinsics use the GNU assembler ".insn" directive, so any stock
 * RISC-V GCC or Clang works -- no patched toolchain needed.
 *
 * Define XCRCIND_SOFT (or build for a non-RISC-V host) to get a bit-exact
 * software model of every instruction instead. The same header then runs the
 * host test suite and serves as a fallback on cores without Xcrcind.
 *
 *   Encoding: R-type, opcode CUSTOM-0 (0x0B), funct7 = 0
 *     funct3 0 crc16m.b | 1 crc16m.h | 2 crc16m.w
 *     funct3 4 crc32.b  | 5 crc32.h  | 6 crc32.w   (3 and 7 reserved)
 */
#ifndef XCRCIND_H
#define XCRCIND_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define XCRCIND_OPCODE        0x0B /* CUSTOM-0 */
#define XCRCIND_F3_CRC16M_B   0
#define XCRCIND_F3_CRC16M_H   1
#define XCRCIND_F3_CRC16M_W   2
#define XCRCIND_F3_CRC32_B    4
#define XCRCIND_F3_CRC32_H    5
#define XCRCIND_F3_CRC32_W    6

#define XCRCIND_MODBUS_INIT   0xFFFFu
#define XCRCIND_CRC32_INIT    0xFFFFFFFFu
#define XCRCIND_CRC32_XOROUT  0xFFFFFFFFu

/* ------------------------------------------------------------------------- */
/* Single instructions: rd = op(rs1 = CRC state, rs2 = data)                 */
/* ------------------------------------------------------------------------- */
#if defined(__riscv) && !defined(XCRCIND_SOFT)

#define XCRCIND__INSN(name, f3)                                               \
  static inline uint32_t name(uint32_t crc, uint32_t data) {                  \
    uint32_t rd;                                                              \
    __asm__(".insn r 0x0B, " #f3 ", 0, %0, %1, %2"                            \
            : "=r"(rd) : "r"(crc), "r"(data));                                \
    return rd;                                                                \
  }

#else /* bit-exact software model */

static inline uint32_t xcrcind_soft_exec(unsigned funct3, uint32_t rs1, uint32_t rs2) {
  const int wide = (funct3 & 4) != 0;            /* 1 = CRC-32, 0 = CRC-16/MODBUS */
  const unsigned nbytes = 1u << (funct3 & 3);    /* .b = 1, .h = 2, .w = 4 */
  const uint32_t poly = wide ? 0xEDB88320u : 0xA001u;
  uint32_t crc = wide ? rs1 : (rs1 & 0xFFFFu);
  for (unsigned i = 0; i < nbytes; i++) {        /* least significant byte first */
    crc ^= (rs2 >> (8 * i)) & 0xFFu;
    for (int k = 0; k < 8; k++)
      crc = (crc & 1u) ? (crc >> 1) ^ poly : (crc >> 1);
  }
  return crc;
}

#define XCRCIND__INSN(name, f3)                                               \
  static inline uint32_t name(uint32_t crc, uint32_t data) {                  \
    return xcrcind_soft_exec(f3, crc, data);                                  \
  }

#endif

XCRCIND__INSN(xcrc16m_b, 0) /* CRC-16/MODBUS, 1 byte  (data[7:0])          */
XCRCIND__INSN(xcrc16m_h, 1) /* CRC-16/MODBUS, 2 bytes (data[7:0] first)    */
XCRCIND__INSN(xcrc16m_w, 2) /* CRC-16/MODBUS, 4 bytes (data[7:0] first)    */
XCRCIND__INSN(xcrc32_b,  4) /* CRC-32,        1 byte                       */
XCRCIND__INSN(xcrc32_h,  5) /* CRC-32,        2 bytes                      */
XCRCIND__INSN(xcrc32_w,  6) /* CRC-32,        4 bytes                      */

#undef XCRCIND__INSN

/* ------------------------------------------------------------------------- */
/* Buffer helpers: byte steps up to word alignment, then one instruction per  */
/* 32-bit word. Assumes a little-endian target (all RISC-V cores are).        */
/* ------------------------------------------------------------------------- */
typedef uint32_t __attribute__((may_alias)) xcrcind_word_t;

/** Continue a CRC-16/MODBUS computation (raw state in, raw state out). */
static inline uint16_t xcrc_modbus_update(uint16_t crc, const void *buf, size_t len) {
  const uint8_t *p = (const uint8_t *)buf;
  uint32_t c = crc;
  while (len && ((uintptr_t)p & 3u)) { c = xcrc16m_b(c, *p++); len--; }
  while (len >= 4) { c = xcrc16m_w(c, *(const xcrcind_word_t *)p); p += 4; len -= 4; }
  if (len >= 2) { c = xcrc16m_h(c, (uint32_t)p[0] | ((uint32_t)p[1] << 8)); p += 2; len -= 2; }
  if (len) { c = xcrc16m_b(c, *p); }
  return (uint16_t)c;
}

/** CRC-16/MODBUS of a whole frame. Transmit the result low byte first. */
static inline uint16_t xcrc_modbus(const void *buf, size_t len) {
  return xcrc_modbus_update(XCRCIND_MODBUS_INIT, buf, len);
}

/** Continue a CRC-32 computation on the raw (non-inverted) state. */
static inline uint32_t xcrc32_update(uint32_t crc, const void *buf, size_t len) {
  const uint8_t *p = (const uint8_t *)buf;
  while (len && ((uintptr_t)p & 3u)) { crc = xcrc32_b(crc, *p++); len--; }
  while (len >= 4) { crc = xcrc32_w(crc, *(const xcrcind_word_t *)p); p += 4; len -= 4; }
  if (len >= 2) { crc = xcrc32_h(crc, (uint32_t)p[0] | ((uint32_t)p[1] << 8)); p += 2; len -= 2; }
  if (len) { crc = xcrc32_b(crc, *p); }
  return crc;
}

/** CRC-32 (IEEE 802.3 / zlib / PNG) of a buffer. */
static inline uint32_t xcrc32(const void *buf, size_t len) {
  return xcrc32_update(XCRCIND_CRC32_INIT, buf, len) ^ XCRCIND_CRC32_XOROUT;
}

#ifdef __cplusplus
}
#endif

#endif /* XCRCIND_H */
