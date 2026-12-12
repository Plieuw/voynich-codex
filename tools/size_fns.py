#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Build the main-loop code for size (build.py): the functions defined in SIZE_FILES get LLVM's
minsize (about -Oz) while everything else (the sound, render and ISR code, the flash and OTA code,
the main loop) keeps -Os. The JieLi clang 4 has no '#pragma clang attribute' and its minsize
attribute is an error on variables, so build.py compiles felucca.c to LLVM IR without the
optimizer, this script adds 'minsize' to those definitions, and the IR is then compiled at -Os
(without the edit, that round trip is byte-identical to compiling felucca.c directly).

VOYNICH CODEX v0.3.3 (the user's wish, 12 Dec: do more with the chipset): the other way round for the DSP. At -Os the
PI32v2 backend takes the chip's hardware divider for every division, by constants and powers of two too (x / 2,
x * 4 / 27, x / 32767 in the sample loops: a divide where a shift or a multiply-high would do; tools/chipset_probe.py
counted ~250 in the audio functions). The functions SPEED_FILES define lose 'optsize' (a copy of their attribute
group without it), so the backend lowers those divisions to shifts and the chip's 32 x 32 -> 64 multiply, and the
inliner treats them as -O2 would. Every other function, the platform layer included, keeps its attributes and so
its code (chipset_probe.py compares them).
  size_fns.py IN.ll OUT.ll"""
import re
import sys
from pathlib import Path

_ROOT = Path(__file__).resolve().parents[1]
SRC = _ROOT / "firmware" / "src" if (_ROOT / "firmware" / "src").is_dir() else _ROOT / "src"   # either layout
# the UI, the stores, the editor and the console: main loop only, never called by sound code; and (1.1) every
# other file without DSP: USB, MIDI, the sequencer, the drawing, the LCD, OTA, ... Of those, what an interrupt
# reaches (ISR_ROOTS and everything they call or name, from the IR) keeps -Os (isr_reach)
SIZE_FILES = ["ui.c", "panel.c", "storage.c", "storage_hw.c", "usb.c", "midi_uart.c", "lcd.c", "gfx.c", "ota.c",
              "ota_hw.c", "main.c", "libc.c"]
SPEED_FILES = ["synth.c", "osc_models.c", "filter.c", "fx.c", "dsp_prim.h"]   # (v0.3.3) the DSP: built for speed
ISR_ROOTS = ("fm1_alnk0_irq", "fm1_timer5_irq")      # hal/fm1_isr.S: the audio ISR, the key / LED scan (+ USB poll)
DEF = re.compile(r"^(?:static|void|int|uint\w*|int\w*|const)\b[^;=(]*?\b([A-Za-z_]\w*)\s*\(", re.M)
IR_DEF = re.compile(r"^(define [^\n]*?@\"?([\w.]+)\"?\([^\n]*\)(?: unnamed_addr| local_unnamed_addr)?)( #\d+[^\n]*\{)$",
                    re.M)


def definitions(text):
    """names of the functions text defines (a signature at column 0 whose ')' is followed by '{')"""
    names = []
    text = re.sub(r"/\*.*?\*/|//[^\n]*", " ", text, flags=re.S)        # comments (none hold code)
    for m in DEF.finditer(text):
        i, depth = m.end() - 1, 0
        while i < len(text):
            depth += {"(": 1, ")": -1}.get(text[i], 0)
            i += 1
            if depth == 0:
                break
        rest = re.sub(r"^(__attribute__\s*\(\(.*?\)\)\s*)+", "", text[i:i + 200].lstrip())
        if rest.startswith("{"):
            names.append(m.group(1))
    return names


def speed_names():
    names = set()
    for f in SPEED_FILES:
        if (SRC / f).exists():
            names.update(definitions((SRC / f).read_text()))
    return names


ATTR = re.compile(r"^attributes #(\d+) = \{ ([^\n]*) \}$", re.M)


def size_names():
    names = set()
    for f in SIZE_FILES:
        if (SRC / f).exists():                                    # (a file you removed or renamed: skipped)
            names.update(definitions((SRC / f).read_text()))
    return names


IR_BODY = re.compile(r"^define [^\n]*?@\"?([\w.]+)\"?\((.*?)^\}", re.M | re.S)
IR_REF = re.compile(r"@\"?([\w.]+)\"?")


def isr_reach(ir):
    """the functions an interrupt can run: ISR_ROOTS and, transitively, every function their bodies call or
    name (a pointer taken there counts as called), from the unoptimised IR (before inlining: a superset)"""
    body = {m.group(1): m.group(2) for m in IR_BODY.finditer(ir)}
    seen, todo = set(), [r for r in ISR_ROOTS if r in body]
    while todo:
        f = todo.pop()
        if f in seen:
            continue
        seen.add(f)
        todo += [g for g in IR_REF.findall(body[f]) if g in body and g not in seen]
    return seen


def main(src, dst):
    ir = Path(src).read_text()
    isr = isr_reach(ir)
    names, hit = size_names() - isr, set()

    speed, fast, clones = speed_names() - names, set(), {}
    groups = {int(m.group(1)): m.group(2) for m in ATTR.finditer(ir)}
    top = max(groups) if groups else 0

    def unsized(gid):                            # (a copy of group gid without optsize: its number)
        nonlocal top
        if gid not in clones:
            top += 1
            clones[gid] = top
        return clones[gid]

    def mark(m):
        if m.group(2) in speed:
            g = re.match(r" #(\d+)", m.group(3))
            if g and "optsize" in groups.get(int(g.group(1)), "").split():
                fast.add(m.group(2))
                return m.group(1) + f" #{unsized(int(g.group(1)))}" + m.group(3)[g.end():]
            return m.group(0)
        if m.group(2) not in names:
            return m.group(0)
        hit.add(m.group(2))
        return m.group(1) + " minsize" + m.group(3)
    out = IR_DEF.sub(mark, ir)
    for gid, new in sorted(clones.items()):
        out += f"attributes #{new} = {{ " + " ".join(w for w in groups[gid].split() if w != "optsize") + " }\n"
    Path(dst).write_text(out)
    print(f"speed: {len(fast)} DSP functions built for speed (optsize off)")
    print(f"size: {len(hit)} main-loop functions built for size ({len(names) - len(hit)} not in this build; "
          f"{len(size_names() & isr)} reached from an interrupt kept -Os)")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:3]))
