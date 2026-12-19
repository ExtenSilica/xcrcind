#!/usr/bin/env python3
"""Xcrcind bench input: the 1024-byte buffer from examples/neorv32/main.c.

The fill is the package xorshift, seed 0x12345678. The benchmark uses
the first 1024 bytes. The file is the mailbox image: magic, n_in, then
the payload.
"""
import struct
import sys
import zlib

MAGIC = 0x5853494E
N = 1024


def payload():
    out = bytearray()
    s = 0x12345678
    for _ in range(N):
        s ^= (s << 13) & 0xFFFFFFFF
        s ^= (s >> 17) & 0xFFFFFFFF
        s ^= (s << 5) & 0xFFFFFFFF
        s &= 0xFFFFFFFF
        out.append(s & 0xFF)
    return bytes(out)


def modbus(data):
    c = 0xFFFF
    for b in data:
        c ^= b
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
            c &= 0xFFFF
    return c


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: gen_input.py xs_input.bin")
    body = payload()
    blob = struct.pack("<II", MAGIC, len(body)) + body
    with open(sys.argv[1], "wb") as handle:
        handle.write(blob)
    print(
        f"xs_input {len(blob)} bytes n_in {len(body)} "
        f"crc32 0x{zlib.crc32(body) & 0xFFFFFFFF:08x} "
        f"crc16 0x{modbus(body):04x}"
    )


if __name__ == "__main__":
    main()
