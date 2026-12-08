#!/usr/bin/env python3
"""Copies clang's x86-64 profile runtime without its stack guard checks.

The runtime in the build container is built for Linux, where every thread keeps a guard value
at %fs:0x28. The console makes no such promise, so each read of it becomes the constant 0:
the guard is stored and compared as 0. Usage: pgo_runtime.py <in.a> <out.a>
"""
import re
import sys

data = open(sys.argv[1], "rb").read()
count = 0


def replace(m):
    global count
    count += 1
    rex, op, modrm = m.group(1)[0], m.group(2)[0], m.group(3)[0]
    reg, high = (modrm >> 3) & 7, bool(rex & 4)
    if op == 0x8B:  # mov %fs:0x28, reg  ->  mov $0, reg (flags untouched, as before)
        new = (b"\x41" if high else b"") + bytes([0xB8 + reg]) + bytes(4)
    else:  # cmp %fs:0x28, reg  ->  test reg, reg (equal exactly when the stored guard is 0)
        new = bytes([0x4D if high else 0x48, 0x85, 0xC0 | reg << 3 | reg])
    return new + b"\x90" * (len(m.group(0)) - len(new))


out = re.sub(rb"\x64([\x48\x4c])([\x8b\x3b])([\x04\x0c\x14\x1c\x24\x2c\x34\x3c])\x25\x28\x00\x00\x00", replace, data)
if not count or len(out) != len(data):
    sys.exit("pgo_runtime.py: no stack guard reads found in " + sys.argv[1])
open(sys.argv[2], "wb").write(out)
print("profile runtime: %d stack guard reads removed" % count)
