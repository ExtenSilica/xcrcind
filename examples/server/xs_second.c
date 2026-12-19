/* Xcrcind: CRC-32 and CRC-16/MODBUS of 1 KB, both sides with word loads.
 *
 * xs_ref: no tables. Both CRCs fold whole words with sparse multiples of their polynomials, the
 * idea of Chorba (Russell, arXiv:2412.16398) with multiples for a 32-bit core and 1 KB.
 * xs_acc: xcrc32.w and xcrc16m.w, one word each.
 * The output is the CRC-32 and the CRC-16, little-endian, 6 bytes. */
#include <stddef.h>
#include <stdint.h>
#include "xcrcind.h"
#include "xs.h"

#define N 1024u
#define NWORD (N / 4u)

/* CRC-32 without tables for most of the buffer. x^2848 + x^2816 + x^1312 + x^1152 + x^512 +
 * x^416 + x^160 + 1 is a multiple of the CRC-32 polynomial and its terms are whole words
 * apart: a word folds into the words 1, 48, 53, 73, 76, 84 and 89 places later. */
static uint32_t crc32_fold(const uint32_t *w) {
  uint32_t buf[NWORD - 89 + 1], *y = buf, p = 0xFFFFFFFFu;
  for (const uint32_t *end = buf + 48; y != end; y += 4, w += 4) {
    y[0] = p ^= w[0];
    y[1] = p ^= w[1];
    y[2] = p ^= w[2];
    y[3] = p ^= w[3];
  }
  for (const uint32_t *end = buf + 53; y != end; y++) *y = p ^= *w++ ^ y[-48];
  for (const uint32_t *end = buf + 73; y != end; y += 4, w += 4) {
    y[0] = p ^= w[0] ^ y[-48] ^ y[-53];
    y[1] = p ^= w[1] ^ y[-47] ^ y[-52];
    y[2] = p ^= w[2] ^ y[-46] ^ y[-51];
    y[3] = p ^= w[3] ^ y[-45] ^ y[-50];
  }
  for (const uint32_t *end = buf + 76; y != end; y++) *y = p ^= *w++ ^ y[-48] ^ y[-53] ^ y[-73];
  for (const uint32_t *end = buf + 84; y != end; y += 4, w += 4) {
    y[0] = p ^= w[0] ^ y[-48] ^ y[-53] ^ y[-73] ^ y[-76];
    y[1] = p ^= w[1] ^ y[-47] ^ y[-52] ^ y[-72] ^ y[-75];
    y[2] = p ^= w[2] ^ y[-46] ^ y[-51] ^ y[-71] ^ y[-74];
    y[3] = p ^= w[3] ^ y[-45] ^ y[-50] ^ y[-70] ^ y[-73];
  }
  for (const uint32_t *end = buf + 89; y != end; y++) *y = p ^= *w++ ^ y[-48] ^ y[-53] ^ y[-73] ^ y[-76] ^ y[-84];
  for (const uint32_t *end = buf + 167; y != end; y++) *y = p ^= *w++ ^ y[-48] ^ y[-53] ^ y[-73] ^ y[-76] ^ y[-84] ^ y[-89];
  /* 89 words left. x^274 + x^93 + x^75 + x^19 + x^11 + 1 is another multiple, short enough
   * to bring them down to eight. t holds the folded words, with zeros on both sides. */
  uint32_t pad[9 + 81 + 9], *t = pad + 9, r = p;
  for (unsigned i = 0; i < 9; i++) pad[i] = t[81 + i] = 0;
#define SHORT (((t[-8] ^ t[-6]) << 7) ^ ((t[-9] ^ t[-7]) >> 25) ^ (t[-8] << 18) ^ (t[-9] >> 14) \
               ^ (t[-7] << 31) ^ (t[-8] >> 1) ^ (t[-5] << 21) ^ (t[-6] >> 11))
  for (const uint32_t *end = y + 48; y != end; y++, t++) { *t = r ^ *w++ ^ y[-48] ^ y[-53] ^ y[-73] ^ y[-76] ^ y[-84] ^ y[-89] ^ SHORT; r = 0; }
  for (const uint32_t *end = y + 5; y != end; y++, t++) { *t = r ^ *w++ ^ y[-53] ^ y[-73] ^ y[-76] ^ y[-84] ^ y[-89] ^ SHORT; r = 0; }
  for (const uint32_t *end = y + 20; y != end; y++, t++) { *t = r ^ *w++ ^ y[-73] ^ y[-76] ^ y[-84] ^ y[-89] ^ SHORT; r = 0; }
  for (const uint32_t *end = y + 3; y != end; y++, t++) { *t = r ^ *w++ ^ y[-76] ^ y[-84] ^ y[-89] ^ SHORT; r = 0; }
  for (const uint32_t *end = y + 5; y != end; y++, t++) { *t = r ^ *w++ ^ y[-84] ^ y[-89] ^ SHORT; r = 0; }
  /* Eight words: the polynomial itself, a word at a time. The inverse of P modulo x^32 is
   * P^31, and only P, P^2 and P^4 have terms below x^32. */
  r = 0;
#define WORD(x) do { r ^= (x); r ^= r << 24; r ^= (r << 12) ^ (r << 18) ^ (r << 20); \
    r ^= (r << 6) ^ (r << 9) ^ (r << 10) ^ (r << 16) ^ (r << 20) ^ (r << 21) ^ (r << 22) ^ (r << 24) \
       ^ (r << 25) ^ (r << 27) ^ (r << 28) ^ (r << 30) ^ (r << 31); \
    r ^= (r >> 26) ^ (r >> 23) ^ (r >> 22) ^ (r >> 16) ^ (r >> 12) ^ (r >> 11) ^ (r >> 10) ^ (r >> 8) \
       ^ (r >> 7) ^ (r >> 5) ^ (r >> 4) ^ (r >> 2) ^ (r >> 1); } while (0)
  for (const uint32_t *end = y + 3; y != end; y++, t++) WORD(*w++ ^ y[-84] ^ y[-89] ^ SHORT);
  for (const uint32_t *end = y + 5; y != end; y++, t++) WORD(*w++ ^ y[-89] ^ SHORT);
  return ~(r ^ SHORT);
}

/* CRC-16/MODBUS without tables. P = x^16 + x^15 + x^2 + 1 has four terms, and so has every
 * P^(2^k) = x^(16 m) + x^(15 m) + x^(2 m) + 1, m = 2^k. With m = 32 the terms are whole words
 * apart, so a word folds into the words 1, 14 and 16 places later with three XORs. The
 * smaller powers fold the last words the same way, and P^2 ends in one word. */
static uint16_t crc16_fold(const uint32_t *w) {
  uint32_t buf[NWORD], *y = buf, p;
  y[0] = p = w[0] ^ 0xFFFFu;
  for (unsigned i = 1; i < 14; i++) y[i] = p ^= w[i];
  for (unsigned i = 14; i < 16; i++) y[i] = p ^= w[i] ^ y[i - 14];
#define F(i) y[i] = p ^= w[i] ^ y[(int)(i) - 14] ^ y[(int)(i) - 16]
  const uint32_t *end = buf + NWORD - 16;
  for (y += 16, w += 16; y != end; y += 8, w += 8) { F(0); F(1); F(2); F(3); F(4); F(5); F(6); F(7); }
  uint32_t r[16], t;                       /* sixteen words left: y[i - 1] only reaches the first */
  for (unsigned i = 0; i < 14; i++) r[i] = w[i] ^ y[(int)i - 14] ^ y[(int)i - 16];
  r[0] ^= p; r[14] = w[14] ^ y[-2]; r[15] = w[15] ^ y[-1];
  p = 0;
  for (unsigned i = 0; i < 8; i++) {       /* P^16: 16 bits, 7 words, 8 words */
    t = r[i] ^ (p >> 16); if (i == 7) t ^= r[0];
    r[i] = p = t ^ (t << 16);
  }
  r[8] ^= (p >> 16) ^ r[1] ^ r[0];
  for (unsigned i = 1; i < 7; i++) r[8 + i] ^= r[1 + i] ^ r[i];
  r[15] ^= r[7];
  uint32_t c = 0;
  for (unsigned i = 8; i < 15; i++) {      /* P^2: 2, 28 and 32 bits */
    t = r[i] ^ c;
    t ^= t << 2; t ^= t << 4; t ^= t << 8; t ^= t << 16;
    p = t << 28; t ^= p ^ (p << 2);
    c = t ^ (t >> 4) ^ (t >> 30);
  }
  t = r[15] ^ c;                           /* P itself on the last word: 1, 14 and 16 bits */
  t ^= t << 1; t ^= t << 2; t ^= t << 4; t ^= t << 8; t ^= t << 16;
  t ^= (t << 14) ^ (t << 15) ^ (t << 28) ^ (t << 30);
  return (uint16_t)((t >> 16) ^ (t >> 18) ^ (t >> 31));
}

static void store_both(uint8_t *out, uint32_t crc32, uint16_t crc16) {
  *(uint32_t *)(void *)out = crc32;
  *(uint16_t *)(void *)(out + 4) = crc16;
}

__attribute__((noinline))
void xs_ref(const uint8_t *in, size_t n_in, uint8_t *out) {
  if (n_in < N) return;
  const uint32_t *w = (const uint32_t *)(const void *)in;
  store_both(out, crc32_fold(w), crc16_fold(w));
}

__attribute__((noinline))
void xs_acc(const uint8_t *in, size_t n_in, uint8_t *out) {
  if (n_in < N) return;
  const uint32_t *w = (const uint32_t *)(const void *)in, *end = w + NWORD;
  uint32_t a = 0xFFFFFFFFu, b = 0xFFFFu;
#define EIGHT(f, c) c = f(c, p[0]); c = f(c, p[1]); c = f(c, p[2]); c = f(c, p[3]); \
                    c = f(c, p[4]); c = f(c, p[5]); c = f(c, p[6]); c = f(c, p[7])
  for (const uint32_t *p = w; p != end; p += 8) { EIGHT(xcrc32_w, a); }
  for (const uint32_t *p = w; p != end; p += 8) { EIGHT(xcrc16m_w, b); }
  store_both(out, ~a, (uint16_t)b);
}
