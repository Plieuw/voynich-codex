#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""VOYNICH CODEX: the 128 composed sounds of PRESETS (the user's wish, 8 Dec), written to firmware/src/patches.h.

  gen_patches.py [OUT.h] [--levels LEVELS.txt]

Eight books of sixteen, each a section of the manuscript or a kind of sound:
  HORTUS (the plants), ASTRA (the stars), ROSA (the rosettes), BALNEUM (the baths), NEBULA (pads), RADIX (basses),
  PLECTRUM (plucks and keys), SERGE CODEX (v0.3.7: the six Serge models, the rectifiers, the new FX, the VOYNICH
  MATRIX and the SEQ + ARP phrases with their LOGIC). Every value is one the pages can set (the user: no cheating):
  FOLD and FX in their pages' order, the matrix lanes and LOGIC as HOME shows them.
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
         "TUBE NET", "MERIDIAN", "COMPLEX", "ANIMISTIC", "TRIPTYCH", "FOLD CASCADE", "MEDICINE", "RELIGION",
         "SERGE TRIPLEX", "SERGE MIRROR", "SERGE RUNG", "SERGE TRIPLE", "SERGE SLOPE", "SERGE WAVE MULT"]
S_TRIPLEX, S_MIRROR, S_RUNG, S_TRIPLE, S_SLOPE, S_WAVEMULT = range(26, 32)
LVL = [(70, 30, 64, 64), (64, 30, 127, 0), (23, 64, 0, 64), (64, 64, 40, 50), (64, 64, 40, 30), (50, 80, 50, 40),
       (64, 90, 50, 70), (64, 40, 30, 80), (40, 50, 30, 60), (30, 50, 0, 40), (20, 50, 20, 20), (0, 0, 40, 64),
       (40, 50, 70, 40), (40, 20, 40, 30), (50, 30, 80, 90), (30, 30, 70, 60), (50, 50, 40, 60), (70, 80, 50, 40),
       (40, 40, 80, 40), (40, 80, 90, 30), (70, 40, 30, 40), (54, 72, 48, 64), (40, 64, 80, 48), (72, 52, 64, 40),
       (48, 64, 56, 72), (48, 52, 64, 24), (48, 76, 82, 64), (64, 42, 72, 50), (52, 72, 80, 64), (56, 88, 72, 82),
       (52, 72, 76, 80), (64, 80, 72, 64)]
(FX_OFF, FX_CONST, FX_CELEST, FX_CHOIR, FX_GARDEN, FX_METAL, FX_BOTAN, FX_ALCH, FX_ORGANIC, FX_FRACTAL, FX_TAPE,
 FX_ENSEMBLE, FX_REVERSE, FX_HARMONIC, FX_GLASS, FX_SHIMMER, FX_GATE, FX_FORMANT, FX_ROOT, FX_MERCURY, FX_GRAVITY,
 FX_ORGANISM, FX_SCLOUD, FX_SECHO, FX_VELLUM, FX_GATED, FX_SIX) = range(27)
NFOLD = 12                                       # dsp_prim.h: SINE .. FEEDBACK, HALF RECTIFY, FULL RECTIFY
F_HALF, F_FULL = 10, 11
# the VOYNICH MATRIX (HOME): sources and destinations (ui.c MATRIX_SRC_NAME / MATRIX_DST_NAME)
M_LFOA, M_LFOB, M_LFOC, M_LFOD, M_VEL, M_PITCH, M_BEAT, M_SH, M_SEQ, M_ARP, M_LOGIC = range(11)
D_TIMBRE, D_MOTION, D_SPACE, D_FOLDDRV, D_FOLDBIAS, D_XMOD, D_FILTA, D_FILTB, D_ORGX, D_FXA, D_FXB, D_FXMIX, D_OUT = range(13)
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
    ["TRIPLEX SEAL", "MIRROR SAINT", "RUNG LADDER", "TRIPLE ROOT", "SLOPE ORACLE", "WAVE MULTIPLY", "LOGIC GARDEN",
     "HALF MOON", "FULL MOON", "CLOUD SERGE", "FOLD ECHO", "VELLUM PLATE", "GATED CRYPT", "SIX SCRIBES", "PATCH OF EVA",
     "VOYNICH MATRIX"],
]
# (v0.5.3, the user: no models, FX or folds that sound alike) only those still offered: models CHAR_ORDER (synth.c),
# FX FX_ORDER (fx.c), folds FOLD_ORDER (dsp_prim.h)
FOLD_SHOWN = [0, 1, 3, 4, 7, 8, 9, 11]          # SINE LOCKHART SERGE WRAP SPECTRAL CROSS FEEDBACK FULL RECTIFY
BOOKS = [   # models, envelope families, filter worlds, FX, reverbs, players (how many of 16 play by themselves, which)
    # v0.4.8 (the user, 14 Dec: "make the presets' sounds timeless, with an acoustic touch, within the current scope"):
    # the models that can sound like wood, string, reed, pipe, bell and water first; the envelopes of plucking,
    # striking, bowing and blowing; folds and drive left out (SERGE CODEX keeps a little); FX and rooms that could be
    # real spaces, the wet modest; the velocity opening the filter as a player's touch does; fewer that play alone
    dict(models=[0, 4, 7, 6, 22, S_TRIPLE], env=["blown", "bowed", "pluck"], worlds=[FW_LIVING, FW_FORMANT, FW_LIVING],
         fx=[FX_OFF, FX_SIX, FX_OFF, FX_FRACTAL], rev=[REV_VESSEL, REV_SILVER],
         play=3, players=["arp", "seq", "cube"], slope=[SLOPE_TRIG]),
    dict(models=[1, 11, 15, 16, 12], env=["struck", "pad"], worlds=[FW_LIVING, FW_OFF, FW_COLLECTIVE],
         fx=[FX_OFF, FX_GARDEN, FX_SIX, FX_OFF], rev=[REV_CATHEDRAL, REV_SILVER],
         play=4, players=["tonnetz", "dual", "arp", "cube"], slope=[SLOPE_TRIG]),
    dict(models=[2, 15, 19, 22, 20], env=["struck", "pluck"], worlds=[FW_OFF, FW_LIVING, FW_PIPE],
         fx=[FX_OFF, FX_OFF, FX_GARDEN, FX_CONST], rev=[REV_CATHEDRAL, REV_SILVER],
         play=4, players=["seq", "arp", "tonnetz", "cube"], slope=[SLOPE_TRIG]),
    dict(models=[3, 17, 18, 19, S_TRIPLE], env=["blown", "bowed"], worlds=[FW_PIPE, FW_FORMANT, FW_LIVING],
         fx=[FX_OFF, FX_SIX, FX_CONST, FX_OFF], rev=[REV_VESSEL, REV_CATHEDRAL],
         play=3, players=["seq", "dual", "cube"], slope=[SLOPE_TRIG]),
    dict(models=[0, 3, 7, 12, 17, 25, 16, 18], env=["pad", "bowed"], worlds=[FW_LIVING, FW_FORMANT, FW_CASCADE],
         fx=[FX_GARDEN, FX_SIX, FX_OFF, FX_OFF], rev=[REV_CATHEDRAL, REV_VESSEL],
         play=2, players=["tonnetz", "cube"], slope=[SLOPE_GATE]),
    dict(models=[3, 2, 18, 10, 7, S_TRIPLE], env=["bass", "pluck"], worlds=[FW_LIVING, FW_CASCADE],
         fx=[FX_OFF, FX_OFF, FX_CONST], rev=[REV_VESSEL],
         play=4, players=["seq", "arp", "dual", "seq"], slope=[SLOPE_TRIG]),
    dict(models=[2, 15, 18, 19, 11, 22, 20], env=["pluck", "struck"], worlds=[FW_OFF, FW_LIVING, FW_PIPE],
         fx=[FX_OFF, FX_OFF, FX_CONST, FX_SIX, FX_SIX], rev=[REV_SILVER, REV_VESSEL],
         play=7, players=["arp", "dual", "arp", "seq", "cube", "tonnetz"], slope=[SLOPE_TRIG]),
    # SERGE CODEX (v0.3.7, the user's wish 13 Dec: every new function): the six Serge models, the rectifiers, the
    # five new FX, the VOYNICH MATRIX on every sound, SEQ + ARP phrases with their LOGIC, the new ARP modes; since
    # v0.4.8 with acoustic envelopes, gentle folds and real rooms too
    dict(models=[S_TRIPLE, 4, 7, 6, 20, 8], env=["pluck", "bowed", "struck", "blown"],
         worlds=[FW_LIVING, FW_FORMANT, FW_PIPE, FW_OFF], fx=[FX_SCLOUD, FX_SECHO, FX_OFF, FX_OFF, FX_SIX, FX_OFF],
         rev=[REV_VESSEL, REV_CATHEDRAL, REV_SILVER], play=6,
         players=["combo", "newarp", "combo", "seqform", "newarp", "combo"], slope=[SLOPE_TRIG, SLOPE_GATE]),
]
# the envelopes of playing (ATTACK DECAY SUSTAIN RELEASE), as the hand does it on an acoustic instrument
ENV = {"pluck": ((0, 3), (55, 85), (0, 15), (45, 75)), "struck": ((0, 2), (85, 112), (0, 12), (75, 105)),
       "bowed": ((28, 55), (50, 80), (92, 112), (55, 80)), "blown": ((12, 30), (40, 70), (88, 108), (30, 55)),
       "pad": ((50, 80), (50, 80), (95, 115), (80, 100)), "bass": ((0, 6), (45, 70), (60, 95), (25, 45))}


def k(r, lo, hi):
    return max(0, min(127, r.randint(lo, hi)))


def around(r, v, spread):
    return k(r, v - spread, v + spread)


def patch(book, i):
    r = random.Random(book * 1000 + i * 7 + 11)
    b = BOOKS[book]
    m = b["models"][i % len(b["models"])] if i < 2 * len(b["models"]) else r.choice(b["models"])
    lvl = [max(12, min(112, around(r, v, 22))) for v in LVL[m]]   # (the models' middle ground: no extremes)
    if m == 2:                                   # (ROSETTA struck at its very end is thin and quiet)
        lvl[0] = max(lvl[0], 28)
    if m == 1:                                   # (ASTRA near harmony: the note, little entropy)
        lvl[0] = k(r, 0, 25)
    fam = b["env"][i % len(b["env"])]
    env = [k(r, lo, hi) for lo, hi in ENV[fam]]
    vca = [100, k(r, 54, 74), k(r, 70, 110), k(r, 0, 25) if fam != "bass" else k(r, 15, 50)]
    if fam in ("bowed", "blown", "pad") and r.random() < 0.6:   # (a player's vibrato: slow, shallow)
        lfo = [k(r, 35, 55), k(r, 4, 16), k(r, 20, 60), k(r, 0, 30)]
    else:
        lfo = [40, 0, 32, 0]
    # FOLD in the page's own order (EDIT): DRY DRIVE BIAS TYPE; DRY 0 is off. TYPE: twelve folds, the rectifiers last
    fold = [0, 30, 64, 0]
    if book == 7:                                # (SERGE CODEX only, and gently: a wood's grain, not a distortion)
        t = 7 if i in (7, 8) else r.randrange(7)  # (a place in FOLD_SHOWN: the rectifier last)
        fold = [k(r, 30, 70), k(r, 10, 35), k(r, 54, 74), (t * 128 + 64) // len(FOLD_SHOWN)]
    w = r.choice(b["worlds"])
    filt = [90, 30, 0, 40]
    if w == FW_LIVING:
        filt = [k(r, 60, 100) if fam != "bass" else k(r, 45, 75), k(r, 10, 40), 0, k(r, 20, 60)]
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
    if book == 7 or (book == 3 and r.random() < 0.3):   # (a body's resonance: subtle)
        org = [k(r, 0, 40), k(r, 10, 45), k(r, 0, 40), k(r, 0, 90)]
    fxa = r.choice(b["fx"])
    if book == 7 and i in (9, 10, 11, 12, 13):   # (one sound each for five of the FX kept)
        fxa = [FX_SCLOUD, FX_SECHO, FX_GRAVITY, FX_ORGANISM, FX_SIX][i - 9]
    fx = [k(r, 15, 40) if fxa else 50, k(r, 30, 80), k(r, 30, 75), k(r, 25, 75)]   # (the page's order: MIX first)
    # the reverb layer (DRY/WET SIZE DECAY DAMPING): pads and stars wetter, basses nearly dry
    rva = r.choice(b["rev"])
    wet = {"pad": (30, 55), "bass": (0, 12), "pluck": (15, 35), "struck": (20, 40), "bowed": (20, 40),
           "blown": (15, 35)}[fam]
    rev = [k(r, *wet), k(r, 45, 95), k(r, 40, 85), k(r, 50, 90)]   # (real rooms: damped, not endless)
    # the SLOPE (RISE FALL DEPTH DEST): on most sounds, to the filter where there is one, else into the FX
    sla = r.choice(b["slope"])
    slope = [20, 60, 64, 0]
    if r.random() < 0.7 and w != FW_OFF:   # (an acoustic note is brightest at its start: the SLOPE on the filter)
        dests = [SL_FILT_A]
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
        rate = r.choice([22, 44, 44, 66]) if fam != "pad" else r.choice([0, 22])   # (unhurried)
        if kind == "seq":
            seq = [r.choice([8 + 7 * 119 // 15 + 1, 127, 8 + 11 * 119 // 15 + 1]), rate, k(r, 20, 90), k(r, 0, 60)]
        elif kind in ("cube", "tonnetz"):
            seqa = SEQ_CUBE if kind == "cube" else SEQ_TONNETZ
            voice = r.choice([0, 40, 70, 110] if fam != "pad" else [0, 0, 40])
            steps = r.choice([8 + 3 * 119 // 15 + 1, 8 + 5 * 119 // 15 + 1, 8 + 7 * 119 // 15 + 1, 127])
            fourth = k(r, 0, 70) if kind == "cube" else r.randint(0, 7) * 16 + 8
            seq = [steps, rate if fam != "pad" else r.choice([0, 22]), voice, fourth]
        elif kind == "seqform":                  # the SEQ's FORM (mirrored, euclidean, rotating) and EVOLVE
            seq = [r.choice([8 + 7 * 119 // 15 + 1, 127]), rate, k(r, 30, 100), r.choice([1, 2, 3]) * 32 + r.randint(2, 20)]
        elif kind == "newarp":                   # the four new ARP modes (MODE 1..15: IN/OUT, OCTAVE FAN, DRIFT, CIRCULUS)
            arp = [r.choice([2, 6, 10, 14]), rate, k(r, 20, 100), k(r, 30, 100)]
        elif kind == "combo":                    # SEQ + ARP: one phrase, its LOGIC (profile, inputs, inversions)
            seq = [r.choice([8 + 7 * 119 // 15 + 1, 127]), rate, k(r, 30, 100), r.choice([0, 1, 2, 3]) * 32 + r.randint(0, 16)]
            arp = [r.choice([20, 40, 2, 14, 70]), r.choice([rate, rate + 22 if rate < 100 else rate]), k(r, 0, 60), k(r, 40, 90)]
        else:
            arpa = ARP_DUAL if kind == "dual" else ARP_CIRCLE
            modes = 4 if arpa == ARP_DUAL else 5
            mode = 16 + r.randrange(modes) * 112 // modes + 4
            third = k(r, 0, 90) if arpa == ARP_CIRCLE else r.choice([0, 0, r.randint(11, 127)])
            arp = [mode, rate, third, k(r, 30, 100)]
    # the VOYNICH MATRIX (HOME): four lanes, source -> destination x depth (64: none); every SERGE CODEX sound uses it,
    # the others now and then. Only what the page can set: a source 0..10, a destination 0..12, a depth 0..127.
    lanes = [[0, 0, 64], [1, 3, 64], [2, 6, 64], [3, 11, 64]]
    logic = [0, 0, 0, 1, 2, 3]
    n_lanes = r.choice([2, 3]) if book == 7 else 0
    if book != 7 and w != FW_OFF and r.random() < 0.6:   # (the touch: a harder key, a brighter sound)
        lanes[0] = [M_VEL, D_FILTA, r.randint(84, 100)]
    playing = seq[0] >= 8 or arp[0] != 0
    choices = [(M_LFOA, D_FILTA), (M_LFOB, D_TIMBRE), (M_LFOC, D_MOTION), (M_VEL, D_FXMIX), (M_PITCH, D_FILTB),
               (M_SH, D_SPACE), (M_BEAT, D_FXA)]
    if fold[0]:
        choices += [(M_LFOD, D_FOLDDRV), (M_VEL, D_FOLDDRV), (M_SH, D_FOLDBIAS)]
    if m == 14:
        choices += [(M_SH, D_XMOD), (M_LFOA, D_XMOD)]
    if any(org[:3]):
        choices += [(M_LFOB, D_ORGX)]
    if fxa:
        choices += [(M_LFOD, D_FXB), (M_PITCH, D_FXA)]
    if playing:
        choices += [(M_SEQ, D_TIMBRE), (M_ARP, D_FILTA), (M_SEQ, D_FXA)]
    if seq[0] >= 8 and arp[0] != 0:
        choices += [(M_LOGIC, D_OUT), (M_LOGIC, D_FILTA)]
    picked = r.sample(choices, min(n_lanes, len(choices)))
    for j, (src, dst) in enumerate(picked):
        d = r.choice([r.randint(80, 100), r.randint(80, 96), r.randint(30, 48)])   # (moderate depths)
        if dst == D_OUT:
            d = r.randint(90, 112)               # (LOGIC opens the level: a gate, never silence)
        lanes[j] = [src, dst, d]
    if seq[0] >= 8 and arp[0] != 0:              # the phrase's LOGIC: profile 0..45, inversions, inputs 0..7
        logic = [r.randrange(46), r.choice([0, 0, 1, 2, 4, 8, 16]), r.randrange(8), r.randrange(8), r.randrange(8),
                 r.randrange(8)]
    matrix = [x for lane in lanes for x in lane]
    return dict(name=NAMES[book][i], m=m, lvl=lvl, adsr=env, vca=vca, lfo=lfo, fold=fold, w=w, filt=filt, org=org,
                fxa=fxa, fx=fx, rva=rva, rev=rev, sla=sla, slope=slope, seqa=seqa, seq=seq, arpa=arpa, arp=arp,
                matrix=matrix, logic=logic)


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
            w.append(f"    /* {['HORTUS', 'ASTRA', 'ROSA', 'BALNEUM', 'NEBULA', 'RADIX', 'PLECTRUM', 'SERGE CODEX'][n // 16]} */")
        q = lambda v: "{" + ", ".join(str(x) for x in v) + "}"
        w.append(f'    {{"{p["name"]}", {p["m"]}, {q(p["lvl"])}, {q(p["adsr"])}, {q(p["vca"])}, {q(p["lfo"])}, '
                 f'{q(p["fold"])}, {p["w"]}, {q(p["filt"])}, {q(p["org"])}, {p["fxa"]}, {q(p["fx"])}, '
                 f'{p["rva"]}, {q(p["rev"])}, {p["sla"]}, {q(p["slope"])}, {p["seqa"]}, {q(p["seq"])}, '
                 f'{p["arpa"]}, {q(p["arp"])}, {q(p["matrix"])}, {q(p["logic"])}}},')
    w.append("};")
    out.write_text("\n".join(w) + "\n")
    print(f"{out}: 128 sounds" + (f", {len(levels)} levelled" if levels else ""))


if __name__ == "__main__":
    main()
