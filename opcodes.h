/* SPDX-License-Identifier: Apache-2.0
 *
 * Inline-assembly intrinsics for Xcrcind's custom instructions, emitted via the
 * GAS ".insn" directive (no custom assembler required). The full C interface,
 * including buffer helpers and a software fallback, lives in sw/xcrcind.h.
 *
 *   #include "opcodes.h"
 *   uint32_t crc = xcrc32_w(0xFFFFFFFFu, word);
 */
#ifndef XCRCIND_OPCODES_H
#define XCRCIND_OPCODES_H

#include "sw/xcrcind.h"

#endif /* XCRCIND_OPCODES_H */
