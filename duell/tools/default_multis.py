#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DUELL default multis: the ONE source of the sixteen default multis M01..M16 and the tool that builds them."""
import importlib.util
import math
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import endb
DIR = ROOT / "tools" / "default_multis"
GEN = ROOT / "build" / "gen_mm"
REC_MAX, MU_G_AT, MB_N, PS_STEP, NAME_MAX = 1916, 20, 7, 9, 12
MU_VER, MU_STEP, UPF_PK, UPF_PT = 11, 7, 112, 107
NX_OF = {8: 28, 9: 30, 10: 31, MU_VER: 0}
ENGINES = ["ANALOG", "DIGITAL", "PHASE", "LOFI", "SAMPLE", "VOICE", "TRIO", "WHEEL", "GRAIN", "PHYS", "DRUM", "NOISE", "FM6", "SLICE", "WAVE"]
MODES = {"DUEL": 0, "STEREO": 1, "LAYER": 2}
NOTE = {n: i for i, n in enumerate(["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"])}

def note(s):
    m = re.fullmatch(r"([A-G]#?)(-?\d)", s)
    return 12 * (int(m.group(2)) + 1) + NOTE[m.group(1)]

SEND = ("P_CHOR", "P_DLY", "P_REV")

def _fm_voices():
    spec = importlib.util.spec_from_file_location("gen_fm6_patches", Path(__file__).resolve().parent / "gen_fm6_patches.py")
    fm = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(fm)
    op = fm.op
    thaw = fm.voice("SLOW THAW", 5, [
        op(r=(95, 55, 45, 75), l=(99, 70, 0, 0), ol=99, kvs=1),
        op(r=(99, 70, 50, 75), l=(99, 40, 0, 0), ol=72, fc=3, ff=17, kvs=5),
        op(r=(90, 52, 45, 75), l=(99, 65, 0, 0), ol=85, fc=2, det=9, kvs=1),
        op(r=(99, 65, 50, 75), l=(99, 45, 0, 0), ol=55, fc=2, kvs=4),
        op(r=(90, 50, 45, 75), l=(99, 65, 0, 0), ol=72, fc=0, kvs=1),
        op(r=(99, 60, 50, 75), l=(99, 50, 0, 0), ol=40, fc=1)], fb=3)
    return {"SLOW_THAW_FM": fm.pack(thaw)}

FM_VOICES = _fm_voices()
MULTIS = [
    dict(slot=1, name="REESE SWAMP", kept=True, mode="LAYER", parts=[dict(sound="REESE BASS"), dict(sound="SQUELCH")],
         what="Reese bass wobbling at 1/4 under a 1/16 acid loop (0.2.11, M01 since 0.2.13: the first start's multi)"),
    dict(slot=2, name="NIGHT ORGAN", mode="LAYER", split="F4",
         g=dict(G_BPM=121, G_SWING=17, G_DTIME="8D", G_DFDBK=31, G_DMIX=90, G_RTYPE="ROOM", G_RSIZE=71, G_DMODE="DIGI"),
         parts=[dict(sound="PEDAL BASS", set=dict(P_AMODE="SEQ", P_ARATE="1/8", P_AGATE=80, P_AHOLD="OFF", P_TRANS=-12, P_VOICE="LEG", P_LEVEL=112),
                     steps=". 0 . 0 . 0 . +12"),
                dict(sound="DRAWBARS", set=dict(P_AMODE="SEQ", P_ARATE="1/8", P_AGATE=100, P_AHOLD="OFF", P_CHRD="MIN7", P_VOIC="CLOSE",
                                                 P_DLY=17, P_REV=21, P_DKSRC="PUMP", P_DKRATE="1/4", P_DKDEP=21, P_LEVEL=104),
                     steps=". 0 . . . 0A . .")]),
    dict(slot=3, name="PAD SPLIT", mode="LAYER", split="F4",
         g=dict(G_BPM=97, G_DTIME="4D", G_DFDBK=37, G_DMIX=71, G_RTYPE="HALL", G_RSIZE=97, G_RDAMP=61, G_DMODE="DIGI"),
         parts=[dict(sound="PLUCK BASS", set=dict(P_TRANS=-12, P_VOICE="LEG", P_LEVEL=112)),
                dict(sound="EMBER GLOW", set={"E:CUT": 71, "P_DLY": 17, "P_REV": 57, "P_M8SRC": "MORPH", "P_M8DST": "CUT", "P_M8AMT": 21, "P_LEVEL": 101},
                     bseed=23709, amt=27)]),
    dict(slot=4, name="DUB CHORD", mode="LAYER",
         g=dict(G_BPM=117, G_DTIME="8D", G_DFDBK=71, G_DCOLOR=47, G_DMIX=97, G_DMODE="DIGI", G_DMDEP=17, G_RTYPE="SPRING", G_RSIZE=77, G_RDAMP=71),
         parts=[dict(sound="BIG STAB", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=37, P_AHOLD="OFF", P_CHRD="MIN7", P_VOIC="CLOSE",
                                                 P_FREEA="u_uf(1700)", P_FREEB=17, P_DLY=77, P_REV=37, P_CHOR=0,
                                                 P_DKSRC="PUMP", P_DKRATE="1/4", P_DKDEP=37, P_LEVEL=109),
                     steps=". . 0 . . . . . . . 0 . . . . ."),
                dict(sound="TIDAL SUB", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=120, P_AHOLD="OFF", P_VOICE="LEG", P_LEVEL=117),
                     steps="-24A . . . . . . . -24 . . -24 . . -19 .")]),
    dict(slot=5, name="WHISPER TIDE", kept=True, mode="LAYER", parts=[dict(sound="DIGITAL PAD"), dict(sound="WHISPER PAD")]),
    dict(slot=9, name="ACID ETHER", kept=True, own=True, mode="LAYER", parts=[dict(sound="RUBBER BAND"), dict(sound="LADDER BASS")],
         what="an acid line over a Moog-style bass, the chorus wobbling it (0.2.1: M04, M06 in 0.2.13 .. 0.2.22; back in 0.2.24)"),
    dict(slot=10, name="WIRED SNAIL", kept=True, mode="LAYER", parts=[dict(sound="SFORZANDO"), dict(sound="GLASS SHARDS")],
         what="brass stab in unison two octaves down under a three-octave glass arp (kept as made in 0.2.1)"),
    dict(slot=11, name="EERIE SIGNAL", kept=True, mode="LAYER", parts=[dict(sound="VESPERS"), dict(sound="JAZZ CLUB")],
         what="choir in diatonic triads, an organ picking notes at random at 1/8 (kept as made in 0.2.1)"),
    dict(slot=12, name="DEAD BUFFER", kept=True, own=True, mode="LAYER", parts=[dict(sound="FROZEN AIR"), dict(sound="MODEM")],
         what="frozen wavetable texture under a modem-noise arp (kept as made in 0.2.1)"),
    dict(slot=13, name="COLD CHAPEL", kept=True, own=True, mode="LAYER", parts=[dict(sound="EVOLVING PAD"), dict(sound="SINGING BOWL")],
         what="evolving pad latched, a singing bowl walking up the chord a half note each, ping-pong delay in a large hall (the original, 0.2.11 .. 0.2.22: M07; M06 in 0.2.24; M13 since 0.2.25, byte for byte)"),
    dict(slot=14, name="GARGLE ACID", kept=True, own=True, mode="LAYER", parts=[dict(sound="GROWL BASS"), dict(sound="SQUELCH")],
         what="a growl bass two octaves down holding the key, a 16-step acid riff on it at 127 BPM (0.2.11 .. 0.2.22: M08; back in 0.2.24)"),
    dict(slot=16, name="SLOW THAW", mode="LAYER",
         what="an FM6 glass sequence on a pentatonic shape over a wide PHASE string pad that fades in and opens slowly (one held key plays for minutes)",
         g=dict(G_BPM=84, G_DTIME="8D", G_DFDBK=47, G_DMIX=71, G_DMODE="PING", G_RTYPE="HALL", G_RSIZE=110, G_RDAMP=51),
         parts=[dict(sound="TUBE BELLS", fm="SLOW_THAW_FM",
                     set={"E:SLOT": 8, "E:ALG": 0, "P_AMODE": "SEQ", "P_ARATE": "1/16", "P_AGATE": 60, "P_AHOLD": "OFF", "P_CHRD": "OFF",
                          "P_FREEA": "u_uf(2500)", "P_FREEB": 30, "P_TWTYPE": 2, "P_CUT2": 9, "P_RES2": 50, "P_BLEND": 0,
                          "P_EQLG": 0, "P_EQMG": 0, "P_EQHG": 0, "P_CHOR": 20, "P_DLY": 47, "P_REV": 61, "P_SPRD": 71, "P_L2RATE": 20,
                          "P_M1SRC": "LFO2", "P_M1DST": "E3", "P_M1AMT": 9, "P_M2SRC": "AT", "P_M2DST": "E3", "P_M2AMT": 7, "P_TRIM": 127, "P_LEVEL": 112},
                     steps="0A . 7 . 12 . . 14 . 7 . 19A . 12 .", bseed=1717, amt=11,
                     locks={"P_FREEA": {0: 52, 2: 60, 4: 66, 7: 48, 9: 58, 11: 72, 13: 55}}),
                dict(sound="SONAR PING",
                     set={"E:WAVE 1": 0, "E:WAVE 2": 1, "E:DCW": 20, "E:ENV": 30, "E:DTN": 10, "E:LINE": 0,
                          "P_ATK": 108, "P_DEC": 110, "P_SUS": 120, "P_REL": 112, "P_E2ATK": 116, "P_E2DEC": 120, "P_E2SUS": 110, "P_E2REL": 112, "P_E2FLT": 0,
                          "P_FREEA": "u_uf(3000)", "P_FREEB": 20, "P_TWTYPE": 2, "P_CUT2": 9, "P_RES2": 30, "P_BLEND": 0,
                          "P_ITYPE": "PHASER", "P_IA": 30, "P_IB": 80, "P_IC": 60, "P_IMIX": 70, "P_EQLG": 0, "P_EQMG": 0, "P_EQHG": 0, "P_CHRD": "POW", "P_VOIC": "OPEN", "P_SPRD": 127,
                          "P_LRATE": 10, "P_LD_SHP": 4, "P_LD_FLT": 0, "P_L2RATE": 12,
                          "P_M1SRC": "AT", "P_M1DST": "SHP", "P_M1AMT": 7, "P_M2SRC": "ENV2", "P_M2DST": "SHP", "P_M2AMT": 30, "P_M3SRC": "LFO2", "P_M3DST": "CUT2", "P_M3AMT": 12,
                          "P_CHOR": 100, "P_DLY": 17, "P_REV": 90, "P_TRIM": 127, "P_LEVEL": 100},
                     bseed=1117, amt=11)]),
]

SPARE = [
    dict(name="VELVET TINES", scene="spare/M06_TINE_STRINGS", mode="LAYER", xf=37,
         what="electric piano over a string pad: harder notes bring the tines forward (XFADE), MORPH opens the strings (M06 in 0.2.23)",
         g=dict(G_BPM=77, G_DTIME="4D", G_DFDBK=27, G_DMIX=71, G_DMODE="DIGI", G_RTYPE="PLATE", G_RSIZE=77, G_RDAMP=61),
         parts=[dict(sound="VELVET BOW", set=dict(P_REV=47, P_M8SRC="MORPH", P_M8DST="CUT", P_M8AMT=21, P_LEVEL=101), bseed=25230, amt=27),
                dict(sound="DX REBIRTH", set=dict(P_DLY=11, P_REV=31, P_LEVEL=112), amt=27)]),
    dict(name="BOWL & WIND", scene="spare/M07_BOWL_AND_WIND", mode="LAYER",
         what="cinematic drone: a bowed singing bowl an octave down over cold moor wind, both latched; MORPH opens them (M07 in 0.2.23, named COLD CHAPEL then: the record still says so)",
         g=dict(G_BPM=71, G_DTIME="4D", G_DFDBK=71, G_DMIX=97, G_RTYPE="HALL", G_RSIZE=117, G_RDAMP=57, G_DMODE="PING", G_DMDEP=17),
         parts=[dict(sound="SINGING BOWL", set=dict(P_AHOLD="ALL", P_TRANS=-12, P_REV=87, P_DLY=27, P_M8SRC="MORPH", P_M8DST="E3", P_M8AMT=17, P_LEVEL=95),
                     bseed=7869, amt=27),
                dict(sound="MOOR WIND", set=dict(P_AHOLD="ALL", P_REV=71, P_DLY=17, P_M8SRC="MORPH", P_M8DST="CUT", P_M8AMT=11, P_LEVEL=97), amt=27)]),
    dict(name="SEVENOAKS", scene="spare/M14_SEVENOAKS", mode="LAYER", tribute=True,
         what="tribute to Kent's rave-era duo: a 1/16 FM bell arpeggio over two octaves above a phase-distortion string pad (M14 in 0.2.23)",
         g=dict(G_BPM=127, G_DTIME="8D", G_DFDBK=41, G_DMIX=90, G_DMODE="PING", G_RTYPE="HALL", G_RSIZE=97, G_RDAMP=61),
         parts=[dict(sound="LAMPLIGHT", set=dict(P_CHRD="OFF", P_REV=57, P_M8SRC="MORPH", P_M8DST="SHP", P_M8AMT=17, P_LEVEL=90)),
                dict(sound="FROST BELLS", set=dict(P_AMODE="UP", P_ARATE="1/16", P_AOCT=2, P_AGATE=71, P_AHOLD="OFF", P_DLY=37, P_REV=47, P_LEVEL=93))]),
    dict(name="BASILDON", scene="spare/M13_BASILDON", mode="LAYER", tribute=True,
         what="tribute to Essex synth-pop: an 8th-note FM bass sequence under a ring-modulated metal riff, 80s plate (M13 in 0.2.23 .. 0.2.25)",
         g=dict(G_BPM=117, G_DTIME="8D", G_DFDBK=31, G_DMIX=77, G_DMODE="PING", G_RTYPE="PLATE", G_RSIZE=71, G_RDAMP=57),
         parts=[dict(sound="FM BASS 2", set=dict(P_AMODE="SEQ", P_ARATE="1/8", P_AGATE=71, P_AHOLD="OFF", P_TRANS=-12, P_LEVEL=109),
                     steps="0A 0 0 0 0 0 0 +7"),
                dict(sound="TIN TOLL", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=57, P_AHOLD="OFF", P_DLY=31, P_REV=41, P_LEVEL=101),
                     steps="+12A . +19 +12 . +22 +19 . +12A . +15 +17 . +19 . +10")]),
    dict(name="MONO DUEL", scene="spare/M08_MONO_DUEL", mode="DUEL",
         what="two dry mono voices for outboard effects: a chip-Moog bass hard left, a square lead with glide hard right (M08 in 0.2.23 .. 0.2.25; the only default multi in DUEL)",
         g=dict(G_BPM=117, G_DTIME="1/8", G_DFDBK=31, G_DMIX=77, G_DMODE="DIGI", G_RTYPE="ROOM", G_RSIZE=51),
         parts=[dict(sound="BREADBIN", set=dict(P_VOICE="LEG", P_TRANS=-12, P_CHOR=0, P_DLY=0, P_REV=0, P_DKDEP=0, P_LEVEL=117)),
                dict(sound="SQUARE LEAD", set=dict(P_VOICE="LEG", P_CHOR=0, P_DLY=0, P_REV=0, P_LEVEL=117))]),
]

def apply_owner(multis):
    f = ROOT / "tools" / "owner_multis.py"
    if not f.exists():
        return multis
    spec = importlib.util.spec_from_file_location("owner_multis", f)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    out = list(multis)
    for o in mod.OWNER_MULTIS:
        if o.get("slot") not in range(1, 17):
            sys.exit("default_multis: owner_multis.py: slot %r" % o.get("slot"))
        e = dict(o, kept=True, own=True)
        out = [m for m in out if m["slot"] != e["slot"]] + [e]
    return sorted(out, key=lambda m: m["slot"])

MULTIS = apply_owner(MULTIS)

def _lists():
    src = (ROOT / "firmware" / "src" / "params.c").read_text()
    out = {}
    for m in re.finditer(r"static const char \*const (N_\w+)\[\]\s*=\s*\{(.*?)\};", src, re.S):
        body = re.sub(r"/\*.*?\*/", "", m.group(2), flags=re.S)
        out[m.group(1)] = [s.replace("\\n", " ") for s in re.findall(r'"((?:[^"\\]|\\.)*)"|\b0\b', body)]
    return out

LISTS = _lists()
P_LIST = {"P_AMODE": "N_AMODE", "P_ARATE": "N_DIV", "P_AHOLD": "N_HOLD", "P_CHRD": "N_CHRD", "P_VOIC": "N_VOIC", "P_VOICE": "N_VOICE",
          "P_LSYNC": "N_LSYNC", "P_ITYPE": "N_ITYPE", "P_DKSRC": "N_DKSRC", "P_DKRATE": "N_DIV", "P_M8SRC": "N_MSRC", "P_M8DST": "N_MDST",
          **{"P_M%dSRC" % i: "N_MSRC" for i in range(1, 8)}, **{"P_M%dDST" % i: "N_MDST" for i in range(1, 8)},
          "P_SDIV": "N_DIV"}
G_LIST = {"G_DTIME": "N_DIV", "G_RTYPE": "N_RTYPE", "G_DMODE": "N_DMODE", "G_SHPITCH": "N_SHP"}
RETIRED = {("G_SHPITCH", "BOTH"): 2}

def value(lists, key, v):
    if isinstance(v, int):
        return v
    if v.startswith("u_uf("):
        hz = float(v[5:-1])
        return max(0, min(82, round(82 * math.log(hz / 30) / math.log(16000 / 30))))
    names = LISTS[lists[key]]
    if (key, v) in RETIRED:
        return RETIRED[(key, v)]
    if v not in names:
        sys.exit("default_multis: %s has no value %r (%s)" % (key, v, ", ".join(names)))
    return names.index(v)

def _gen_sounds():
    spec = importlib.util.spec_from_file_location("gen_duell_sounds", ROOT / "tools" / "gen_duell_sounds.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod

def sounds():
    spec = importlib.util.spec_from_file_location("duell_sounds", ROOT / "tools" / "duell_sounds.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return _gen_sounds().with_owner(mod.SOUNDS)

def resolve(snd):
    by = {s["name"]: s for s in snd}
    for m in MULTIS + SPARE:
        for p in m["parts"]:
            if p["sound"] not in by:
                sys.exit("default_multis: M%02d %s: no default sound %r" % (m.get("slot", 0), m["name"], p["sound"]))
            s = by[p["sound"]]
            p["eng"], p["idx"] = ENGINES.index(s["engine"]), s["idx"]

_EDIT = {}

def edit_key(eng, label):
    if not _EDIT:
        engines, _ = _gen_sounds().parse_engines()
        for i, e in engines.items():
            _EDIT[e["name"]] = {r[0]: k for k, r in enumerate(e["edit"])}
    labels = _EDIT.get(ENGINES[eng], {})
    if label not in labels:
        sys.exit("default_multis: %s has no EDIT value %r (%s)" % (ENGINES[eng], label, ", ".join(labels)))
    return "P_E0 + %d" % labels[label]

def emit(path):
    lines = ["/* generated by tools/default_multis.py: the default multis built by tests/gen_default_multis.c (do not edit) */",
             "static const multi_t MM[] = {"]
    for m in MULTIS:
        if m.get("kept"):
            continue
        g = []
        for k, v in m.get("g", {}).items():
            g += [k, str(value(G_LIST, k, v))]
        split = note(m["split"]) + 1 if m.get("split") else 0
        lines.append('    {"%s", %d, %d, %d, %d, {%s}, {' % (m["name"], m["slot"] - 1, MODES[m["mode"]], m.get("xf", 0), split,
                                                         ", ".join(g + ["END"])))
        for p in m["parts"]:
            st = []
            for k, v in p.get("set", {}).items():
                if k.startswith("E:"):
                    st += [edit_key(p["eng"], k[2:]), str(v)]
                else:
                    st += [k, str(value(P_LIST, k, v))]
            steps = p.get("steps")
            n = len(steps.split()) if steps else 16
            fmv = "(const uint8_t[]){%s}" % ", ".join(map(str, FM_VOICES[p["fm"]])) if p.get("fm") else "0"
            lines.append('        {%d, %d, "%s", {%s}, %s, %d, %d, %d, %s},' % (p["eng"], p["idx"], p["sound"], ", ".join(st + ["END"]),
                                                                       '"%s"' % steps if steps else "0", n, p.get("bseed", 0), p.get("amt", 0), fmv))
        lines.append("    }},")
    lines.append("};")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines) + "\n")

BOOT_H = """/* tools/default_multis.py: no default multis (the build of the generator itself) */
#define DF_TEST_MULTIS DUELL_TEST_MODE
#define DF_N 0u
static const uint8_t DF_SLOT[1] = {0};
static const uint16_t DM_LEN[1] = {0};
static const uint16_t DM_AT[1] = {0};
static const uint8_t DM_REC[1] = {0};
"""

def build():
    snd = sounds()
    resolve(snd)
    emit(GEN / "default_multis_def.h")
    (GEN / "duell_multis.h").write_text(BOOT_H)
    exe = ROOT / "build" / "host" / "gen_default_multis"
    exe.parent.mkdir(parents=True, exist_ok=True)
    cc = ["cc", "-O1", "-w", "-DDUELL_TEST_MODE=1", "-I" + str(GEN), "-Ibuild/gen", "-Ifirmware/src", "-Itests", '-DFELUCCA_VERSION="x"',
          "-o", str(exe), "tests/gen_default_multis.c", "-lm"]
    if subprocess.run(cc, cwd=ROOT).returncode:
        sys.exit("default_multis: tests/gen_default_multis.c does not compile (run DUELL/gen_only.py first: build/gen)")
    if subprocess.run([str(exe), "build", str(DIR)], cwd=ROOT).returncode:
        sys.exit("default_multis: the build failed")
    add_locks()
    want = {"M%02d.bin" % m["slot"] for m in MULTIS}
    for f in DIR.glob("M*.bin"):
        if f.name not in want:
            f.unlink()
            print("removed", f.name)
    check(snd)

def add_locks():
    P = p_ids()
    for m in MULTIS:
        ev = bytes(x for t, p in enumerate(m["parts"]) for pid, st in p.get("locks", {}).items()
                   for k, v in sorted(st.items()) for x in ((t << 6) | k, P[pid] | 0x80, v & 255))
        if m.get("kept") or not ev:
            continue
        f = DIR / ("M%02d.bin" % m["slot"])
        b = f.read_bytes()
        _, end = parts_of(b)
        n = b[end]
        b = b[:end] + bytes([n + len(ev) // 3]) + b[end + 1:end + 1 + 3 * n] + ev + b[end + 1 + 3 * n:]
        f.write_bytes(b)

def part_vals(b, at):
    codes, bit = endb.get_list(b, 8 * (at + 5 + b[at + 4]), b[at], endb.MULTI)
    return dict(codes), bit // 8

def parts_of(b):
    np_, pos, out = b[1], MU_G_AT + 2 * b[2], []
    for _ in range(2):
        out.append((b[pos], b[pos + 1], pos))
        flags, nb = b[pos + 3], b[pos + 4]
        pos = part_vals(b, pos)[1] if b[0] == MU_VER else pos + 5 + nb + np_ + NX_OF[b[0]]
        pos += 8 + MU_STEP * sum(bin(x).count("1") for x in b[pos:pos + 8]) + ((UPF_PT if b[0] == MU_VER else UPF_PK) if flags & 1 else 0)
    return out, pos

def g_ids():
    core = re.sub(r"//[^\n]*", " ", re.sub(r"/\*.*?\*/", " ", (ROOT / "firmware" / "src" / "core.h").read_text(), flags=re.S))
    m = re.search(r"enum\s*\{\s*G_BPM\b(.*?)G_COUNT", core, re.S)
    names = ["G_BPM"] + re.findall(r"\b(G_\w+)\b", m.group(1))
    ids = {}
    for i, n in enumerate(names):
        ids.setdefault(n, i)
    for a, b in re.findall(r"#define\s+(G_\w+)\s+(G_\w+)\b", core):
        if b in ids and a not in ids:
            ids[a] = ids[b]
    return ids

def stored_globals():
    g = g_ids()
    one = {g[n] for n in ("G_BPM", "G_SWING", "G_RTYPE", "G_RLOCUT", "G_PINGSPREAD", "G_DMDEP", "G_DMRATE", "G_DMODE", "G_SHPITCH", "G_SHMOD")}
    one |= set(range(g["G_DTIME"], g["G_CDEPTH"] + 1))
    return sorted(one)

def check_record(m, b, by_idx, P):
    slot, err = m["slot"], []
    if len(b) > REC_MAX or len(b) < MU_G_AT or b[0] not in NX_OF or b[2] != len(stored_globals()):
        return ["M%02d: not a version %d record of at most %d bytes" % (slot, MU_VER, REC_MAX)]
    raw = b[8:20].split(b"\0")[0]
    if raw.decode("ascii", "replace") != m["name"] or any(not 32 <= c <= 126 for c in raw) or len(m["name"]) > NAME_MAX:
        err.append("M%02d: name is %r, expected %r" % (slot, raw, m["name"]))
    if b[4] != MODES[m["mode"]]:
        err.append("M%02d: MODE byte %d, expected %d (%s)" % (slot, b[4], MODES[m["mode"]], m["mode"]))
    parts, pos = parts_of(b)
    for t, (eng, idx, at) in enumerate(parts):
        have = by_idx.get((ENGINES[eng] if eng < len(ENGINES) else "?", idx))
        if have != m["parts"][t]["sound"]:
            err.append("M%02d part %d: engine %d sound %d is %r, expected %r" % (slot, t + 1, eng, idx, have, m["parts"][t]["sound"]))
        v = at + 5 + b[at + 4]
        if not b[at + 4]:
            err.append("M%02d part %d: no End B block" % (slot, t + 1))
        if b[0] == MU_VER:
            got = part_vals(b, at)[0]
            val = lambda n, d: endb.rng(eng, P[n])[0] + got[P[n]] if P[n] in got else d
        else:
            val = lambda n, d: b[v + P[n]] - 64
        if val("P_FREED", 1) not in (1, 2):
            err.append("M%02d part %d: the multimode filter's SLOPE is not 1 or 2" % (slot, t + 1))
        if val("P_DKSRC", 3) not in (0, 1, 2, 3):
            err.append("M%02d part %d: DUCK SRC is not PUMP / PART / MIDI / OFF" % (slot, t + 1))
    n = b[pos]
    if pos + 1 + 3 * n + 2 != len(b):
        err.append("M%02d: record length does not match its parts" % slot)
    else:
        split = b[-1]
        want = note(m["split"]) + 1 if m.get("split") else 0
        if not m.get("kept") and split != want:
            err.append("M%02d: SPLIT byte %d, expected %d" % (slot, split, want))
    gi = stored_globals().index(g_ids()["G_RLOCUT"])
    locut = b[MU_G_AT + 2 * gi] | b[MU_G_AT + 2 * gi + 1] << 8
    if locut != 75 and not m.get("own"):
        err.append("M%02d: reverb LOW CUT %d, not the default 75" % (slot, locut))
    return err

def p_ids():
    core = re.sub(r"//[^\n]*", " ", re.sub(r"/\*.*?\*/", " ", (ROOT / "firmware" / "src" / "core.h").read_text(), flags=re.S))
    m = re.search(r"enum\s*\{\s*P_LEVEL\b(.*?)P_COUNT", core, re.S)
    names = ["P_LEVEL"] + re.findall(r"\b(P_\w+)\b", m.group(1))
    return {n: i for i, n in enumerate(names)}

def check_similar(entries):
    bad, allowed = [], []
    for i, a in enumerate(entries):
        for b in entries[i + 1:]:
            why = None
            if set(a[3]) == set(b[3]):
                why = "the same two sounds"
            elif any(a[3][t] == b[3][t] for t in (0, 1)) and a[2] == b[2] and a[4] == b[4]:
                why = "the same part %d sound (%s) in the same MODE and split" % (1 if a[3][0] == b[3][0] else 2, a[3][0] if a[3][0] == b[3][0] else a[3][1])
            elif sorted(a[5]) == sorted(b[5]) and a[2] == b[2]:
                why = "the same kind: %s + %s in the same MODE" % ("/".join(a[5][0]), "/".join(a[5][1]))
            if why:
                line = "M%02d %s and M%02d %s: %s" % (a[0], a[1], b[0], b[1], why)
                own = (len(a) > 6 and a[6]) or (len(b) > 6 and b[6])
                (allowed if own else bad).append(line + (" (allowed)" if own else ""))
    return bad, allowed

def selftest():
    k = lambda e1, c1, e2, c2: ((e1, c1), (e2, c2))
    base = (1, "A", 2, ("REESE BASS", "SQUELCH"), 0, k("WAVE", "BASS", "ANALOG", "BASS"), False)
    cases = [((2, "B", 2, ("SQUELCH", "REESE BASS"), 0, k("ANALOG", "BASS", "WAVE", "BASS"), False), 1, 0),
             ((2, "B", 2, ("REESE BASS", "DRAWBARS"), 0, k("WAVE", "BASS", "WAVE", "KEYS"), False), 1, 0),
             ((2, "B", 2, ("GROWL BASS", "LADDER BASS"), 0, k("WAVE", "BASS", "ANALOG", "BASS"), False), 1, 0),
             ((2, "B", 0, ("REESE BASS", "DRAWBARS"), 0, k("WAVE", "BASS", "WAVE", "KEYS"), False), 0, 0),
             ((2, "B", 2, ("DX REBIRTH", "VELVET BOW"), 0, k("FM6", "KEYS", "ANALOG", "PAD"), False), 0, 0),
             ((2, "B", 2, ("GROWL BASS", "SQUELCH"), 0, k("WAVE", "BASS", "ANALOG", "BASS"), True), 0, 1)]
    ok = True
    for e, want_bad, want_allowed in cases:
        bad, allowed = check_similar([base, e])
        ok &= len(bad) == want_bad and len(allowed) == want_allowed
    print("default_multis: selftest of the similarity check %s" % ("ok" if ok else "FAILED"))
    return ok

def check(snd=None):
    snd = snd or sounds()
    resolve(snd)
    by_idx = {(s["engine"], s["idx"]): s["name"] for s in snd}
    by_idx.update({("TRIO", k): by_idx[("ANALOG", 20 + k)] for k in range(12)})
    cat = {s["name"]: (s["engine"], s["cat"]) for s in snd}
    P = p_ids()
    err, entries = [], []
    if len({m["slot"] for m in MULTIS}) != len(MULTIS) or len({m["name"] for m in MULTIS + SPARE}) != len(MULTIS) + len(SPARE):
        err.append("two multis share a slot or a name (the spare ones counted)")
    if sum(1 for m in MULTIS if m.get("tribute")) > 3:
        err.append("more than three tribute multis")
    for m in MULTIS:
        f = DIR / ("M%02d.bin" % m["slot"])
        if not f.exists():
            err.append("M%02d: %s missing" % (m["slot"], f.name))
            continue
        b = f.read_bytes()
        err += check_record(m, b, by_idx, P)
        if not m.get("stress"):
            snds = (m["parts"][0]["sound"], m["parts"][1]["sound"])
            entries.append((m["slot"], m["name"], b[4], snds, b[-1], (cat[snds[0]], cat[snds[1]]), bool(m.get("own"))))
    for m in SPARE:
        f = ROOT / "tests" / "scenes" / (m["scene"] + ".bin")
        if not f.exists():
            err.append("spare %s: %s missing" % (m["name"], f.name))
        elif f.read_bytes()[0] not in NX_OF:
            print("default_multis: spare %s: %s is record version %d, not %d: not checked (it needs `build` from MULTIS to come back)" % (m["name"], f.name, f.read_bytes()[0], MU_VER))
        else:
            parts, _ = parts_of(f.read_bytes())
            for t, (eng, idx, _at) in enumerate(parts):
                if by_idx.get((ENGINES[eng], idx)) != m["parts"][t]["sound"]:
                    err.append("spare %s part %d: the record holds %r, the list says %r" % (m["name"], t + 1, by_idx.get((ENGINES[eng], idx)), m["parts"][t]["sound"]))
    sim, allowed = check_similar(entries)
    for e in err + sim + allowed:
        print("default_multis:", e)
    print("default_multis: %d multis checked, %d record problems, multi similarity: %d pairs of %d alike, %d allowed; %d spare" % (
        len(MULTIS), len(err), len(sim), len(entries) * (len(entries) - 1) // 2, len(allowed), len(SPARE)))
    return not err and not sim

def listing():
    snd = sounds()
    resolve(snd)
    num = patch_numbers(snd)
    for m in MULTIS:
        print("M%02d %-12s %-6s %-5s %s + %s%s | %s" % (m["slot"], m["name"], m["mode"], "own" if m.get("own") else "kept" if m.get("kept") else "mine",
                                                       *("#%d %s" % (num[p["sound"]], p["sound"]) for p in m["parts"]),
                                                       "  split " + m["split"] if m.get("split") else "", m.get("what", "")))
    for m in SPARE:
        print("--  %-12s %-6s spare %s + %s | %s" % (m["name"], m["mode"], *("#%d %s" % (num[p["sound"]], p["sound"]) for p in m["parts"]), m.get("what", "")))

def patch_numbers(snd):
    out = {}
    for line in (ROOT.parent / "docs" / "PATCH_NUMBERS.md").read_text().splitlines():
        m = re.match(r"\|\s*(\d+)\s*\|\s*(.+?)\s*\|", line)
        if m:
            out[m.group(2).replace(" (NEW)", "")] = int(m.group(1))
    return out

if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    os.chdir(ROOT)
    if cmd == "build":
        build()
        sys.exit(0 if check() else 1)
    if cmd == "check":
        sys.exit(0 if check() else 1)
    if cmd == "selftest":
        sys.exit(0 if selftest() else 1)
    if cmd == "list":
        listing()
        sys.exit(0)
    sys.exit(__doc__)
