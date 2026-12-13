/* SPDX-License-Identifier: Apache-2.0
 *
 * Xcrcind demo: builds a Modbus RTU request and checks an Ethernet-style CRC-32.
 * Runs on any RISC-V core with Xcrcind, or on the host with -DXCRCIND_SOFT.
 */
#include <stdio.h>
#include "../sw/xcrcind.h"

int main(void) {
  /* Modbus RTU: slave 1, read holding registers, start 0, count 10 */
  uint8_t frame[8] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x0A};
  uint16_t crc = xcrc_modbus(frame, 6);
  frame[6] = (uint8_t)(crc & 0xFF); /* CRC goes low byte first */
  frame[7] = (uint8_t)(crc >> 8);

  printf("Xcrcind demo\n");
  printf("Modbus RTU frame:");
  for (int i = 0; i < 8; i++) printf(" %02X", frame[i]);
  printf("\n");
  printf("Modbus frame check (CRC over frame + CRC = 0): %s\n",
         xcrc_modbus(frame, 8) == 0 ? "ok" : "BAD");

  static const char check[] = "123456789";
  printf("CRC-16/MODBUS(\"123456789\") = 0x%04X\n", (unsigned)xcrc_modbus(check, 9));
  printf("CRC-32(\"123456789\")        = 0x%08X\n", (unsigned)xcrc32(check, 9));
  return 0;
}
