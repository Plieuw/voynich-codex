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
PAR = re.compile(r"^\t\t\s*(\S.*)$")        # (the second slot of a dual-issue pair: no address of its own)
FN = re.compile(r"^([A-Za-z_.$][\w.$]*):$")


def run(cmd, **kw):
    r = subprocess.run([str(c) for c in cmd], cwd=SRC, capture_output=True, text=True, **kw)
    return r.returncode, r.stdout + r.stderr


def disasm(obj):
    _, txt = run([OBJDUMP, "-d", obj])
    fns, cur = {}, None
    for ln in txt.splitlines():
        m = FN.match(ln.strip())
        if m and not ln.startswith(" "):
            if not m.group(1).startswith("."):  # (.GJTI... are jump-table targets inside the function before)
                cur = m.group(1)
                fns.setdefault(cur, [])
            continue
        m = INS.match(ln)
        if m and cur:
            ins = m.group(3).strip()
            pair = ins.startswith("\t") or m.group(3).startswith("\t")
            fns[cur].append(("|| " if pair else "") + ins)
            continue
        m = PAR.match(ln)
        if m and cur:
            fns[cur].append("|| " + m.group(1).strip())
    return fns, txt


def mnem(ins):                                    # an instruction's shape: registers R, numbers N, no labels/comments
    ins = re.sub(r"<[^>]*>", "", ins.replace("|| ", "")).split("#")[0]
    ins = re.sub(r"\br\d+\b", "R", ins)
    ins = re.sub(r"-?\b(0x[0-9A-Fa-f]+|\d+)\b", "N", ins)
    return re.sub(r"\s+", " ", ins).strip() or "?"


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
    # the release pipeline (build.py): IR without the optimizer, size_fns.py, then -Os; once with the v0.3.3 speed
    # edit (the DSP without optsize) and once without it (SPEED_FILES emptied): the platform must come out the same
    ll = OUT / "pipe.ll"
    rc, t = run([CLANG, *BASE, "-Os", "-S", "-emit-llvm", "-Xclang", "-disable-llvm-optzns", "-c",
                 "firmware/src/felucca.c", "-o", ll])
    if rc:
        rep.append("## pipeline IR FAILED\n```\n" + t[:3000] + "\n```")
    else:
        sys.path.insert(0, str(SRC / "tools"))
        import size_fns
        for name, speed in (("pipe_release", False), ("pipe_speed", True)):
            keep = size_fns.SPEED_FILES
            size_fns.SPEED_FILES = keep if speed else []
            size_fns.main(ll, OUT / f"{name}.ll")
            size_fns.SPEED_FILES = keep
            rc, t = run([CLANG, "-target", "pi32v2", "-Os", "-c", OUT / f"{name}.ll", "-o", OUT / f"{name}.o"])
            if rc:
                rep.append(f"## {name} FAILED\n```\n" + t[:3000] + "\n```")
                continue
            results[name], _ = disasm(OUT / f"{name}.o")
        if "pipe_release" in results and "pipe_speed" in results:
            a, b = results["pipe_release"], results["pipe_speed"]
            speed = size_fns.speed_names()
            diff = [k for k in a if k not in speed and k in b and a[k] != b[k]]
            same = [k for k in a if k not in speed and k in b and a[k] == b[k]]
            rep.append(f"## the speed edit: functions outside the DSP files identical: {len(same)}, changed: "
                       f"{len(diff)} {diff[:40]}")
            def div(fns, keys):
                return sum(1 for k in keys for i in fns.get(k, []) if re.search(r"= r\d+ / r\d+ \(", i))
            dsp = [k for k in a if k in speed or k in ("synth_render", "voice_render", "model_sample", "fx_block")]
            rep.append("| | insns DSP | divides DSP | insns total |\n|---|---|---|---|\n" + "\n".join(
                f"| {n} | {sum(len(results[n].get(k, [])) for k in dsp)} | {div(results[n], dsp)} | "
                f"{sum(len(v) for v in results[n].values())} |" for n in ("pipe_release", "pipe_speed")))
            for k in ("synth_render", "voice_render", "model_sample", "fx_block", "rev_block", "filter_a", "pf_fold"):
                rep.append(f"{k}: insns {len(a.get(k, []))} -> {len(b.get(k, []))}, divides {div(a, [k])} -> {div(b, [k])}")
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
            pass
        results[name] = fns
    obj = OUT / "ours_Os_g.o"
    rc, t = run([CLANG, *[f for f in BASE if f != "-g0"], "-g", "-Os", "-c", "firmware/src/felucca.c", "-o", obj])
    if not rc:
        _, txt = run([OBJDUMP, "-d", "-l", obj])
        where, divs, lines_seen = "?", collections.Counter(), 0
        for ln in txt.splitlines():
            m = re.search(r"(firmware/src/[\w./]+\.[ch]):(\d+)", ln)
            if m:
                where = f"{m.group(1).split('/')[-1]}:{m.group(2)}"
                lines_seen += 1
                continue
            m = INS.match(ln)
            if m and re.search(r"= r\d+ / r\d+ \(", m.group(3)):
                divs[where] += 1
        audio = [(w, n) for w, n in divs.items() if w.split(":")[0] in
                 ("synth.c", "osc_models.c", "dsp_prim.h", "filter.c", "fx.c", "keys.c", "events.c")] or list(divs.items())
        sample = [l for l in txt.splitlines() if ".c:" in l or ".h:" in l][:8]
        rep.append("line-mark sample:\n```\n" + "\n".join(sample) + "\n```")
        rep.append(f"## hardware divides by source line, audio files ({sum(n for _, n in audio)} of {sum(divs.values())};"
                   f" {lines_seen} line marks)\n```\n" +
                   "\n".join(f"{n:4} {w}" for w, n in sorted(audio, key=lambda x: -x[1])[:150]) + "\n```")
    else:
        rep.append("## -g compile failed\n```\n" + t[:2000] + "\n```")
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
    pairs = {n: sum(1 for f in results[n].values() for i in f if i.startswith("|| ")) for n in names}
    rep.append("dual-issue second slots (whole firmware): " + ", ".join(f"{n} {pairs[n]}" for n in names))
    rep.append("total instructions: " + ", ".join(f"{n} {sum(len(f) for f in results[n].values())}" for n in names))
    for n in names[1:]:
        m = collections.Counter(mnem(i) for f in results[n].values() for i in f)
        new = {k: v for k, v in m.items() if k not in base_m}
        rep.append(f"## {n}: instructions not in ours ({len(new)})\n```\n" +
                   "\n".join(f"{k:16} {v}" for k, v in sorted(new.items(), key=lambda kv: -kv[1])) + "\n```")
        regs = collections.Counter(r for f in results[n].values() for i in f
                                   for r in re.findall(r"\b([a-z][a-z_]*\d*)\b", re.sub(r"<[^>]*>", "", i).split("#")[0])
                                   if not re.fullmatch(r"(r\d+|sp|psr|rets|reti|if|goto|call|rti|csync|b|h|d|u|s|"
                                                       r"rep|nop|jump|return|r\d+_r\d+)", r))
        rep.append(f"other words in operands in {n} (registers, modifiers): " + (", ".join(f"{k} x{v}" for k, v in regs.most_common(40))
                                                               or "none found"))
        for h in ("voice_render", "osc_sample", "filter_voice", "fdn_run"):
            hit = [k for k in results[n] if k == h or k.startswith(h + ".")]
            if hit:
                seg = results[n][hit[0]][:400]
                (OUT / f"{n}__{h}.s").write_text("\n".join(seg))
    def stats(ins):
        return (len(ins), sum(1 for i in ins if re.search(r"= R / R|/ r\d+ \(", mnem(i)) or re.search(r" / r\d+", i)),
                sum(1 for i in ins if re.search(r"\*", i)), sum(1 for i in ins if re.search(r"\bcall\b", i)),
                sum(1 for i in ins if re.match(r"(\|\| )?rep\b", i)))
    for n in ("ours_Os", "O2", "O2_r3_simd_fp_rep"):
        if n not in results:
            continue
        rows = sorted(((k, *stats(v)) for k, v in results[n].items()), key=lambda r: -r[1])[:70]
        rep.append(f"## {n}: biggest functions (insns, divides, multiplies, calls, rep loops)\n```\n" +
                   "\n".join(f"{r[1]:6} {r[2]:4} {r[3]:4} {r[4]:4} {r[5]:3}  {r[0]}" for r in rows) + "\n```")
        callees = collections.Counter()
        for k in ("synth_render", "voice_render", "fx_block", "rev_block", "voice_c1_job"):
            for kk in [x for x in results[n] if x == k or x.startswith(k + ".")]:
                for i in results[n][kk]:
                    m = re.search(r"call [^<]*<([^+ >:]+)", i)
                    if m:
                        callees[(k, m.group(1))] += 1
        rep.append(f"## {n}: calls from the audio entry points\n```\n" +
                   "\n".join(f"{v:4} {a} -> {b}" for (a, b), v in callees.most_common(60)) + "\n```")
    for fname in ("model_sample", "voice_render", "synth_render", "fx_block", "rev_block", "fdn_run", "filter_a",
                  "pf_fold", "fm1_alnk0_irq"):
        body = results["ours_Os"].get(fname, [])
        ctx = []
        for k, i in enumerate(body):
            if re.search(r"= r\d+ / r\d+ \(", i):
                ctx.append(" ; ".join(body[max(0, k - 3):k + 1]))
        if ctx:
            rep.append(f"## divides in {fname} (ours, with the 3 instructions before)\n```\n" + "\n".join(ctx[:120]) + "\n```")
    allm = collections.Counter(mnem(i) for f in results["ours_Os"].values() for i in f)
    rep.append("## ours: instruction shapes (top 40)\n```\n" + "\n".join(f"{v:7} {k}" for k, v in allm.most_common(40)) + "\n```")
    vr = [k for k in results.get("O2_r3_simd_fp_rep", {}) if k.startswith("voice_render")]
    if vr:
        rep.append("## voice_render, M-VAVE flags, first 160\n```\n" + "\n".join(results["O2_r3_simd_fp_rep"][vr[0]][:160]) + "\n```")
    vr = [k for k in results["ours_Os"] if k.startswith("voice_render")]
    if vr:
        rep.append("## voice_render, ours, first 160\n```\n" + "\n".join(results["ours_Os"][vr[0]][:160]) + "\n```")
    (OUT / "REPORT.md").write_text("\n\n".join(rep))
    print((OUT / "REPORT.md").read_text()[:60000])


if __name__ == "__main__":
    main()
