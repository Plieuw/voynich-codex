#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""What the AC79's DSP core could do for VOYNICH CODEX: compile the firmware's one translation unit with the flags
we use and with the flags M-VAVE's own FM1 SDK uses (open/sdk/Build.ps1 in hawk-chua: -mcpu=r3 -mfprev1 -O2, and at
link -pi32v2-enable-simd, -pi32v2-enable-rep-memop), disassemble each, and report per audio function its size, the
instructions each variant uses that ours does not, and the registers that appear (an ISR saves only r0-r3, psr, rets,
reti: a new accumulator or vector register used in both the main loop and the audio interrupt would need saving).
Nothing here goes into a package: objects only, read and counted.
    JIELI_TOOLCHAIN=... python3 tools/chipset_probe.py build/probe
"""
import collections
import os
import re
import subprocess
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent
OUT = Path(sys.argv[1] if len(sys.argv) > 1 else "build/probe").resolve()
TC = Path(os.environ["JIELI_TOOLCHAIN"]).resolve()
CLANG = TC / "pi32v2" / "bin" / "clang"
OBJDUMP = TC / "common" / "bin" / "objdump"
BASE = ["-target", "pi32v2", "-g0", "-ffunction-sections", "-fno-builtin", "-w",
        "-Ifirmware/hal", "-Ifirmware/src", "-Ibuild/gen", "-DFELUCCA_BLE_RUNTIME=1", "-DFELUCCA_BLE_CENTRAL=3"]
VARIANTS = {
    "ours_Os": ["-Os"],
    "O2": ["-O2"],
    "O2_r3": ["-O2", "-mcpu=r3"],
    "O2_r3_simd": ["-O2", "-mcpu=r3", "-mllvm", "-pi32v2-enable-simd=true"],
    "O2_r3_simd_fp_rep": ["-O2", "-mcpu=r3", "-mfprev1", "-mllvm", "-pi32v2-enable-simd=true",
                          "-mllvm", "-pi32v2-enable-rep-memop", "-mllvm", "-pi32v2-large-program=true"],
}
HOT = ["synth_render", "voice_render", "osc_sample", "model_sample", "filter_voice", "fx_block", "rev_block",
       "fdn_run", "synth_settle", "keys_block", "lfo_advance", "slope_advance", "xmod_capture", "voice_c1_job"]
INS = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")
FN = re.compile(r"^([0-9a-f]+) <([^>]+)>:$")


def run(cmd, **kw):
    r = subprocess.run([str(c) for c in cmd], cwd=SRC, capture_output=True, text=True, **kw)
    return r.returncode, r.stdout + r.stderr


def disasm(obj):
    _, txt = run([OBJDUMP, "-d", obj])
    fns, cur = {}, None
    for ln in txt.splitlines():
        m = FN.match(ln.strip())
        if m:
            cur = m.group(2)
            fns.setdefault(cur, [])
            continue
        m = INS.match(ln)
        if m and cur:
            fns[cur].append(m.group(3).strip())
    return fns, txt


def mnem(ins):
    return re.split(r"[\s(]", ins.replace("{", " ").replace("[", " "), 1)[0] if ins else "?"


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    rep = []
    rc, ver = run([CLANG, "--version"])
    rep.append("## toolchain\n```\n" + ver.strip() + "\n```")
    bins = sorted(p.name for p in (TC / "pi32v2" / "bin").iterdir())
    rep.append("pi32v2/bin: " + ", ".join(bins))
    for tool in ("llc", "pi32v2-llc"):
        if (TC / "pi32v2" / "bin" / tool).exists():
            for arg in ("-mcpu=help", "-mattr=help"):
                _, t = run([TC / "pi32v2" / "bin" / tool, "-march=pi32v2", arg], input="")
                rep.append(f"## {tool} {arg}\n```\n{t.strip()[:6000]}\n```")
    _, t = run([CLANG, "-target", "pi32v2", "-mllvm", "--help-hidden"], input="")
    opts = [l for l in t.splitlines() if "pi32" in l.lower()]
    rep.append("## pi32v2 backend options (-mllvm --help-hidden)\n```\n" + "\n".join(opts)[:8000] + "\n```")
    results = {}
    for name, flags in VARIANTS.items():
        obj = OUT / f"{name}.o"
        rc, t = run([CLANG, *BASE, *flags, "-c", "firmware/src/felucca.c", "-o", obj])
        if rc:
            rep.append(f"## {name}: compile FAILED\n```\n{t.strip()[:3000]}\n```")
            continue
        fns, txt = disasm(obj)
        (OUT / f"{name}.dis").write_text(txt)
        if name == "ours_Os":                   # (the format, for the parser)
            lines = txt.splitlines()
            at = next((k for k, l in enumerate(lines) if "voice_render" in l), 0)
            rep.append("## objdump format sample\n```\n" + "\n".join(lines[:25] + ["..."] + lines[at:at + 40]) + "\n```")
        results[name] = fns
    if "ours_Os" not in results:
        (OUT / "REPORT.md").write_text("\n\n".join(rep))
        return
    base_m = collections.Counter(mnem(i) for f in results["ours_Os"].values() for i in f)
    rep.append("## sizes of the audio functions (instructions)\n")
    names = list(results)
    rep.append("| function | " + " | ".join(names) + " |\n|---|" + "---|" * len(names))
    for h in HOT:
        row = []
        for n in names:
            hit = [k for k in results[n] if k == h or k.startswith(h + ".")]
            row.append(str(sum(len(results[n][k]) for k in hit)) if hit else "-")
        rep.append(f"| {h} | " + " | ".join(row) + " |")
    for n in names[1:]:
        m = collections.Counter(mnem(i) for f in results[n].values() for i in f)
        new = {k: v for k, v in m.items() if k not in base_m}
        rep.append(f"## {n}: instructions not in ours ({len(new)})\n```\n" +
                   "\n".join(f"{k:16} {v}" for k, v in sorted(new.items(), key=lambda kv: -kv[1])) + "\n```")
        regs = collections.Counter(r for f in results[n].values() for i in f for r in re.findall(r"\b([a-z]+\d*)\b", i)
                                   if re.fullmatch(r"(mac\w*|acc\w*|v\d+|q\d+|f\d+|d\d+|fp\w*|maccl|macch|ma\w*)", r))
        rep.append(f"registers beyond r0-r15 used in {n}: " + (", ".join(f"{k} x{v}" for k, v in regs.most_common(40))
                                                               or "none found"))
        for h in ("voice_render", "osc_sample", "filter_voice", "fdn_run"):
            hit = [k for k in results[n] if k == h or k.startswith(h + ".")]
            if hit:
                seg = results[n][hit[0]][:400]
                (OUT / f"{n}__{h}.s").write_text("\n".join(seg))
    allm = collections.Counter(mnem(i) for f in results["ours_Os"].values() for i in f)
    rep.append("## ours: mnemonics\n```\n" + "\n".join(f"{k:16} {v}" for k, v in allm.most_common(80)) + "\n```")
    (OUT / "REPORT.md").write_text("\n\n".join(rep))
    print((OUT / "REPORT.md").read_text()[:20000])


if __name__ == "__main__":
    main()
