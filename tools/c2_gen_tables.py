#!/usr/bin/env python3
"""CODEX 2: the constant tables (sine, note steps, filter warps, envelope rates). python3 tools/c2_gen_tables.py"""
import math, sys
SR = 44117.647  # the FM-1's rate
out = sys.argv[1] if len(sys.argv) > 1 else "firmware/codex2/c2_tables.h"
L = []
w = L.append
w("/* SPDX-License-Identifier: GPL-3.0-only */")
w("/* CODEX 2: constant tables, written by tools/c2_gen_tables.py (do not edit) */")
w("#define C2_SR 44118u")
w("static const int16_t C2_SINE[1025] = {")
v = [round(32767 * math.sin(2 * math.pi * i / 1024)) for i in range(1025)]
for i in range(0, 1025, 16): w("    " + ", ".join(str(x) for x in v[i:i+16]) + ",")
w("};")
w("/* phase step a sample for MIDI note n (2^32 a cycle) */")
w("static const uint32_t C2_NOTE_INC[128] = {")
v = [round(440 * 2 ** ((n - 69) / 12) / SR * 2 ** 32) for n in range(128)]
v = [min(x, 0x7FFFFFFF) for x in v]
for i in range(0, 128, 8): w("    " + ", ".join(f"{x}u" for x in v[i:i+8]) + ",")
w("};")
w("/* the SVF's g = tan(pi f / SR), Q16, for cutoff index 0..255 (20 Hz .. 18 kHz, exponential) */")
w("static const uint32_t C2_SVF_G[256] = {")
v = []
for i in range(256):
    f = 20 * (18000 / 20) ** (i / 255)
    v.append(round(math.tan(math.pi * min(f, 0.45 * SR) / SR) * 65536))
for i in range(0, 256, 8): w("    " + ", ".join(f"{x}u" for x in v[i:i+8]) + ",")
w("};")
w("/* one-pole coefficient (Q16, 1 - e^(-1/(t SR))) for a time 1 ms .. 10 s, knob 0..127 (exponential) */")
w("static const uint16_t C2_RATE[128] = {")
v = []
for i in range(128):
    t = 0.001 * (10000 ** (i / 127))
    v.append(max(1, min(65535, round((1 - math.exp(-1 / (t * SR))) * 65536))))
for i in range(0, 128, 8): w("    " + ", ".join(f"{x}u" for x in v[i:i+8]) + ",")
w("};")
w("/* a mode's decay per sample, Q30 r for a T60 of 20 ms .. 12 s (knob 0..127) */")
w("static const uint32_t C2_DECAY_R[128] = {")
v = []
for i in range(128):
    t60 = 0.02 * (600 ** (i / 127))
    v.append(round(math.exp(-6.9078 / (t60 * SR)) * 2 ** 30))
for i in range(0, 128, 8): w("    " + ", ".join(f"{x}u" for x in v[i:i+8]) + ",")
w("};")
open(out, "w").write("\n".join(L) + "\n")
