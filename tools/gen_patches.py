#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""VOYNICH CODEX: the 128 composed sounds of PRESETS (the user's wish, 8 Dec), written to firmware/src/patches.h.

  gen_patches.py [OUT.h] [--levels LEVELS.txt]

Eight books of sixteen, each a section of the manuscript or a kind of sound:
  HORTUS (the plants), ASTRA (the stars), ROSA (the rosettes), BALNEUM (the baths), NEBULA (pads), RADIX (basses),
  PLECTRUM (plucks and keys), ALCHEMIA (the ORGANISM, folds, mutations).
Each sound: a model and its four knobs, ADSR, VCA, LFO, FOLD, the filter world and its knobs, the ORGANISM, the FX
hybrid and its knobs, and since v0.3.0 (the user's wish, 11 Dec) the reverb layer, the SLOPE and the players: the SEQ
(CODEX, CUBE DANCE, TONNETZ) and the ARP (CIRCLE, DUAL), each with its knobs. Drawn from ranges per book with a fixed seed: the same file every run. --levels takes the
measured level per sound (tests/patch_levels.c prints them) and sets each sound's VCA LEVEL so they sit alike."""
import random
import sys
from pathlib import Path

# CHARACTERS (synth.c) by index, with their knobs at load
MODEL = ["HERBARIUM", "ASTRA", "ROSETTA", "BALNEA", "PHYLLOTAXIS", "ROOT DIST", "BLOOM", "CHEBYSHEV", "ROOT CHAOS",
         "DUAL PHASE", "ORBITAL FM", "ZODIAC", "VECTOR", "HARM FOLD", "CROSS-MOD", "MODAL", "FRACTAL", "HYDROPHONE",
         "TUBE NET", "MERIDIAN", "COMPLEX", "ANIMISTIC", "TRIPTYCH", "FOLD CASCADE", "MEDICINE", "RELIGION"]
LVL = [(70, 30, 64, 64), (64, 30, 127, 0), (23, 64, 0, 64), (64, 64, 40, 50), (64, 64, 40, 30), (50, 80, 50, 40),
       (64, 90, 50, 70), (64, 40, 30, 80), (40, 50, 30, 60), (30, 50, 0, 40), (20, 50, 20, 20), (0, 0, 40, 64),
       (40, 50, 70, 40), (40, 20, 40, 30), (50, 30, 80, 90), (30, 30, 70, 60), (50, 50, 40, 60), (70, 80, 50, 40),
       (40, 40, 80, 40), (40, 80, 90, 30), (70, 40, 30, 40), (54, 72, 48, 64), (40, 64, 80, 48), (72, 52, 64, 40),
       (48, 64, 56, 72), (48, 52, 64, 24)]
(FX_OFF, FX_CONST, FX_CELEST, FX_CHOIR, FX_GARDEN, FX_METAL, FX_BOTAN, FX_ALCH, FX_ORGANIC, FX_FRACTAL, FX_TAPE,
 FX_ENSEMBLE, FX_REVERSE, FX_HARMONIC, FX_GLASS, FX_SHIMMER, FX_GATE, FX_FORMANT, FX_ROOT, FX_MERCURY, FX_GRAVITY,
 FX_ORGANISM) = range(22)
FW_OFF, FW_LIVING, FW_PIPE, FW_CASCADE, FW_FORMANT, FW_COLLECTIVE, FW_OILS, FW_OINTMENTS, FW_SMOKE = range(9)
REV_VESSEL, REV_CATHEDRAL, REV_SILVER, REV_ASCENSION = range(4)
SEQ_CODEX, SEQ_CUBE, SEQ_TONNETZ = range(3)
ARP_CIRCLE, ARP_DUAL = range(2)
SL_FILT_A, SL_FILT_B, SL_FX_A, SL_FX_B, SL_FX_C, SL_FX_MIX, SL_FOLD, SL_ORGAN = range(8)
SLOPE_GATE, SLOPE_TRIG, SLOPE_CYCLE, SLOPE_FOLLOW = range(4)

NAMES = [
    ["ROOTED LIGHT", "GREEN SPIRAL", "SEED VAULT", "PALE BLOSSOM", "MANDRAKE", "FERN CHORUS", "THORN GARDEN",
     "LEAF ORACLE", "BULB MEMORY", "SAP RISING", "NIGHTSHADE", "VINE SCRIPT", "MOSS BELL", "HERB ALCHEMY",
     "WILD SORREL", "ROOT CANON"],
    ["POLAR DUST", "STAR LADDER", "ORBIT HYMN", "ZODIAC WHEEL", "COMET TAIL", "DARK MERIDIAN", "SATURN RING",
     "NEBULA", "PLEIADES", "LUNAR TIDE", "CELESTIAL ROSE", "SIRIUS", "EQUINOX", "STAR NURSERY", "GRAVITY WELL",
     "ASTROLABE"],
    ["NINE ROSETTES", "GOLDEN RATIO", "MEDALLION", "CAUSEWAY", "TOWER BELLS", "HARMONIC SUN", "MIRROR STRING",
     "FRACTAL ROSE", "CIRCLE SCRIPT", "GEOMETER", "SACRED GRID", "TWIN CASTLES", "ROSE WINDOW", "CANON OF 24",
     "SPIRAL DIAL", "LATTICE"],
    ["WARM BATHS", "GREEN WATERS", "PULSE OF LIFE", "BLOOD RIVER", "NYMPH POOL", "TUBE CHOIR", "BREATH VESSEL",
     "HEARTSTREAM", "SPRING SOURCE", "DEEP CISTERN", "FLOWING VEINS", "SALT BATH", "THE MERIDIAN", "AQUEDUCT",
     "WOMB OF WATER", "SILVER SPRING"],
    ["VELLUM HAZE", "INK CLOUD", "SLOW CODEX", "CIPHER DREAM", "QUIET FOLIO", "WINTER HERBAL", "GOLD LEAF",
     "AMBER MIST", "SHADOW TEXT", "LOST ALPHABET", "MONK HALO", "CANDLE SPACE", "FOG GARDEN", "CRYPT CHOIR",
     "PALIMPSEST", "EVENSONG"],
    ["IRON GALL", "ROOT BASS", "EARTH TONGUE", "BASALT", "TAR PIT", "DEEP ROOT", "STONE HEART", "MUD SPRING",
     "CELLAR", "OAK GALL", "LEAD SEAL", "BOG BODY", "UNDERTOW", "GRAVE MOSS", "KILN", "OBSIDIAN"],
    ["QUILL", "SCRIBE", "GLASS SEEDS", "DEW DROPS", "BONE HARP", "RAIN ON SLATE", "LUTE OF ROOTS", "STAR CHIMES",
     "TIN WHISTLE", "HAMMERED GOLD", "CLOCKWORK", "PEBBLE GAME", "MUSIC BOX", "SILVER NEEDLE", "HARPSICHORD",
     "WATER KEYS"],
    ["THE CIPHER", "UNREAD", "EVA SCRIPT", "CHIMERA", "HOMUNCULUS", "ALEMBIC", "PHILOSOPHER", "ELIXIR", "SPIRITUS",
     "OUROBOROS", "GOLEM", "SIGIL", "GRIMOIRE", "RED LION", "QUINTESSENCE", "VOYNICH"],
]
BOOKS = [   # models, envelope, filter worlds, FX, reverbs, players (how many of 16 play by themselves, and which)
    dict(models=[0, 4, 5, 6, 7, 8, 21, 24], env="soft", worlds=[FW_OFF, FW_LIVING, FW_FORMANT, FW_OINTMENTS],
         fx=[FX_GARDEN, FX_BOTAN, FX_ROOT, FX_ORGANIC, FX_REVERSE, FX_OFF], rev=[REV_VESSEL, REV_SILVER],
         play=5, players=["arp", "cube", "seq"], slope=[SLOPE_GATE, SLOPE_CYCLE]),
    dict(models=[1, 9, 10, 11, 12], env="soft", worlds=[FW_OFF, FW_LIVING, FW_COLLECTIVE, FW_SMOKE],
         fx=[FX_CELEST, FX_CONST, FX_HARMONIC, FX_SHIMMER, FX_GLASS, FX_GRAVITY], rev=[REV_ASCENSION, REV_CATHEDRAL],
         play=7, players=["cube", "tonnetz", "dual", "arp"], slope=[SLOPE_CYCLE, SLOPE_FOLLOW]),
    dict(models=[2, 13, 14, 15, 16, 22], env="ring", worlds=[FW_OFF, FW_PIPE, FW_COLLECTIVE],
         fx=[FX_CHOIR, FX_METAL, FX_FRACTAL, FX_MERCURY, FX_FORMANT, FX_CONST], rev=[REV_CATHEDRAL, REV_SILVER],
         play=7, players=["tonnetz", "seq", "arp", "cube"], slope=[SLOPE_TRIG, SLOPE_GATE]),
    dict(models=[3, 17, 18, 19, 23], env="soft", worlds=[FW_OFF, FW_LIVING, FW_FORMANT, FW_PIPE, FW_OILS],
         fx=[FX_ORGANIC, FX_GARDEN, FX_TAPE, FX_ENSEMBLE, FX_GRAVITY, FX_OFF], rev=[REV_VESSEL, REV_CATHEDRAL],
         play=4, players=["seq", "cube", "dual"], slope=[SLOPE_CYCLE, SLOPE_GATE]),
    dict(models=[0, 3, 6, 10, 12, 13, 16, 17, 20, 21, 25], env="pad", worlds=[FW_CASCADE, FW_FORMANT, FW_LIVING, FW_SMOKE],
         fx=[FX_GARDEN, FX_CHOIR, FX_ORGANIC, FX_SHIMMER, FX_ENSEMBLE], rev=[REV_ASCENSION, REV_CATHEDRAL],
         play=3, players=["tonnetz", "cube"], slope=[SLOPE_CYCLE, SLOPE_GATE]),
    dict(models=[3, 5, 7, 8, 9, 10, 20, 18, 23], env="bass", worlds=[FW_LIVING, FW_CASCADE, FW_OINTMENTS],
         fx=[FX_OFF, FX_OFF, FX_CONST, FX_TAPE, FX_GATE], rev=[REV_VESSEL],
         play=6, players=["seq", "seq", "arp", "dual"], slope=[SLOPE_TRIG, SLOPE_FOLLOW]),
    dict(models=[2, 15, 18, 13, 10, 11, 14, 22, 24], env="pluck", worlds=[FW_OFF, FW_PIPE, FW_LIVING],
         fx=[FX_CONST, FX_FRACTAL, FX_CHOIR, FX_BOTAN, FX_GATE, FX_GLASS, FX_REVERSE], rev=[REV_SILVER, REV_VESSEL],
         play=10, players=["arp", "dual", "arp", "seq", "cube", "tonnetz"], slope=[SLOPE_TRIG, SLOPE_GATE]),
    dict(models=list(range(26)), env="any", worlds=list(range(9)),
         fx=[FX_ALCH, FX_BOTAN, FX_METAL, FX_ORGANIC, FX_FRACTAL, FX_CELEST, FX_ORGANISM, FX_MERCURY, FX_ROOT,
             FX_REVERSE, FX_GRAVITY], rev=[0, 1, 2, 3],
         play=7, players=["cube", "tonnetz", "dual", "seq", "arp"], slope=[0, 1, 2, 3]),
]
ENV = {"soft": ((10, 40), (40, 70), (80, 110), (70, 95)), "pad": ((60, 100), (50, 80), (100, 120), (95, 115)),
       "bass": ((0, 8), (40, 60), (70, 100), (30, 50)), "pluck": ((0, 4), (60, 90), (10, 40), (60, 90)),
       "ring": ((0, 20), (50, 80), (40, 90), (70, 100)), "any": ((0, 90), (30, 90), (20, 120), (40, 110))}


def k(r, lo, hi):
    return max(0, min(127, r.randint(lo, hi)))


def around(r, v, spread):
    return k(r, v - spread, v + spread)


def patch(book, i):
    r = random.Random(book * 1000 + i * 7 + 11)
    b = BOOKS[book]
    m = b["models"][i % len(b["models"])] if i < 2 * len(b["models"]) else r.choice(b["models"])
    lvl = [around(r, v, 30) for v in LVL[m]]
    if m == 2:                                   # (ROSETTA struck at its very end is thin and quiet)
        lvl[0] = max(lvl[0], 28)
    env = [k(r, lo, hi) for lo, hi in ENV[b["env"]]]
    vca = [100, k(r, 54, 74), k(r, 70, 110), k(r, 0, 25) if b["env"] != "bass" else k(r, 15, 50)]
    if b["env"] == "pad" or r.random() < 0.3:
        lfo = [k(r, 15, 60), k(r, 10, 35), k(r, 20, 90), k(r, 0, 60)]
    else:
        lfo = [40, 0, 32, 0]
    fold = [0, 30, 64, 127]
    if book == 7 or r.random() < 0.15:
        fold = [r.randint(1, 10) * 12 + 1, k(r, 15, 60), k(r, 44, 84), k(r, 60, 127)]
    w = r.choice(b["worlds"])
    filt = [90, 30, 0, 40]
    if w == FW_LIVING:
        filt = [k(r, 55, 105) if b["env"] != "bass" else k(r, 45, 80), k(r, 15, 70), 0 if r.random() < 0.75 else k(r, 40, 70),
                k(r, 20, 70)]
    elif w == FW_PIPE:
        filt = [r.choice([64, 64, 32, 96, 52, 76]), k(r, 80, 112), k(r, 15, 60), k(r, 30, 70)]
    elif w == FW_CASCADE:
        filt = [k(r, 40, 90), k(r, 10, 50), k(r, 20, 60), k(r, 50, 127)]
    elif w == FW_FORMANT:
        filt = [k(r, 0, 127), k(r, 40, 80), k(r, 20, 70), k(r, 40, 90)]
    elif w == FW_COLLECTIVE:
        filt = [k(r, 0, 60), k(r, 40, 90), k(r, 20, 60), k(r, 40, 80)]
    elif w in (FW_OILS, FW_OINTMENTS, FW_SMOKE):
        filt = [k(r, 50, 105), k(r, 20, 90), k(r, 10, 80), k(r, 30, 90)]
    org = [0, 0, 0, 40]
    if book == 7 or (book in (3, 4) and r.random() < 0.35):
        org = [k(r, 0, 70), k(r, 0, 80), k(r, 0, 80), k(r, 0, 127)]
        if not any(org[:3]):
            org[1] = 50
    fxa = r.choice(b["fx"])
    fx = [k(r, 25, 105), k(r, 25, 100), k(r, 20, 100), k(r, 30, 70) if fxa else 50]
    # the reverb layer (DRY/WET SIZE DECAY DAMPING): pads and stars wetter, basses nearly dry
    rva = r.choice(b["rev"])
    wet = {"pad": (40, 75), "bass": (0, 18), "pluck": (15, 45), "ring": (20, 55)}.get(b["env"], (15, 55))
    rev = [k(r, *wet), k(r, 40, 110), k(r, 40, 105), k(r, 30, 90)]
    # the SLOPE (RISE FALL DEPTH DEST): on most sounds, to the filter where there is one, else into the FX
    sla = r.choice(b["slope"])
    slope = [20, 60, 64, 0]
    if r.random() < 0.7:
        dests = ([SL_FILT_A, SL_FILT_A, SL_FILT_B] if w != FW_OFF else []) + ([SL_FX_A, SL_FX_B, SL_FX_C, SL_FX_MIX] if fxa else [])
        dests += [SL_FOLD] if fold[0] else []
        dests += [SL_ORGAN] if any(org[:3]) else []
        if dests:
            d = r.choice(dests)
            rise = {SLOPE_TRIG: (0, 30), SLOPE_GATE: (20, 80), SLOPE_CYCLE: (55, 100), SLOPE_FOLLOW: (10, 50)}[sla]
            fall = {SLOPE_TRIG: (40, 85), SLOPE_GATE: (40, 95), SLOPE_CYCLE: (55, 100), SLOPE_FOLLOW: (10, 50)}[sla]
            depth = r.choice([k(r, 80, 112), k(r, 80, 112), k(r, 20, 48)])
            if depth < 64 and d in (SL_FILT_A, SL_FILT_B) and filt[0] < 75:   # (closing a dark filter: silence)
                depth = 128 - depth
            slope = [k(r, *rise), k(r, *fall), depth, d * 16 + 8]
    # the players: some sounds play by themselves (a key starts them; nothing held: they wait)
    seqa, seq, arpa, arp = 0, [0, 60, 40, 20], 0, [0, 60, 0, 80]
    if i in PLAYS[book]:
        kind = b["players"][PLAYS[book].index(i) % len(b["players"])]
        rate = r.choice([22, 44, 44, 66, 66, 88]) if b["env"] != "pad" else r.choice([0, 22, 44])
        if kind == "seq":
            seq = [r.choice([8 + 7 * 119 // 15 + 1, 127, 8 + 11 * 119 // 15 + 1]), rate, k(r, 20, 90), k(r, 0, 60)]
        elif kind in ("cube", "tonnetz"):
            seqa = SEQ_CUBE if kind == "cube" else SEQ_TONNETZ
            voice = r.choice([0, 40, 70, 110] if b["env"] != "pad" else [0, 0, 40])
            steps = r.choice([8 + 3 * 119 // 15 + 1, 8 + 5 * 119 // 15 + 1, 8 + 7 * 119 // 15 + 1, 127])
            fourth = k(r, 0, 70) if kind == "cube" else r.randint(0, 7) * 16 + 8
            seq = [steps, rate if b["env"] != "pad" else r.choice([0, 22]), voice, fourth]
        else:
            arpa = ARP_DUAL if kind == "dual" else ARP_CIRCLE
            modes = 4 if arpa == ARP_DUAL else 5
            mode = 16 + r.randrange(modes) * 112 // modes + 4
            third = k(r, 0, 90) if arpa == ARP_CIRCLE else r.choice([0, 0, r.randint(11, 127)])
            arp = [mode, rate, third, k(r, 30, 100)]
    return dict(name=NAMES[book][i], m=m, lvl=lvl, adsr=env, vca=vca, lfo=lfo, fold=fold, w=w, filt=filt, org=org,
                fxa=fxa, fx=fx, rva=rva, rev=rev, sla=sla, slope=slope, seqa=seqa, seq=seq, arpa=arpa, arp=arp)


# which sounds of each book play by themselves (chosen once with a fixed seed, so the books keep their shape)
PLAYS = [sorted(random.Random(500 + bk).sample(range(16), BOOKS[bk]["play"])) for bk in range(8)]


def main():
    a = sys.argv[1:]
    out = Path(a[0]) if a and not a[0].startswith("--") else Path(__file__).resolve().parents[1] / "firmware/src/patches.h"
    levels = {}
    if "--levels" in a:
        for ln in Path(a[a.index("--levels") + 1]).read_text().split("\n"):
            p = ln.split()
            if len(p) >= 2 and p[0].isdigit():
                levels[int(p[0])] = int(p[1])
    rows = []
    names = set()
    for book in range(8):
        for i in range(16):
            p = patch(book, i)
            n = book * 16 + i
            assert p["name"] not in names and len(p["name"]) <= 16, p["name"]
            names.add(p["name"])
            if n in levels and levels[n] > 0:   # (each sound to ~1800 mean |x|: VCA LEVEL 100 is unity, 127 4 x)
                g = 1800 / levels[n]
                p["vca"][0] = max(10, min(127, round(100 * g if g <= 1 else 100 + (g - 1) * 27 / 3)))
            rows.append(p)
    w = ["/* SPDX-License-Identifier: GPL-3.0-only */",
         "/* VOYNICH CODEX: the 128 composed sounds of PRESETS. Generated by tools/gen_patches.py (do not edit; run it",
         " * again, with --levels from tests/patch_levels.c to level them) */",
         "static const patch_t PATCHES[128] = {"]
    for n, p in enumerate(rows):
        if n % 16 == 0:
            w.append(f"    /* {['HORTUS', 'ASTRA', 'ROSA', 'BALNEUM', 'NEBULA', 'RADIX', 'PLECTRUM', 'ALCHEMIA'][n // 16]} */")
        q = lambda v: "{" + ", ".join(str(x) for x in v) + "}"
        w.append(f'    {{"{p["name"]}", {p["m"]}, {q(p["lvl"])}, {q(p["adsr"])}, {q(p["vca"])}, {q(p["lfo"])}, '
                 f'{q(p["fold"])}, {p["w"]}, {q(p["filt"])}, {q(p["org"])}, {p["fxa"]}, {q(p["fx"])}, '
                 f'{p["rva"]}, {q(p["rev"])}, {p["sla"]}, {q(p["slope"])}, {p["seqa"]}, {q(p["seq"])}, '
                 f'{p["arpa"]}, {q(p["arp"])}}},')
    w.append("};")
    out.write_text("\n".join(w) + "\n")
    print(f"{out}: 128 sounds" + (f", {len(levels)} levelled" if levels else ""))


if __name__ == "__main__":
    main()
