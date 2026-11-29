#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DUELL default sounds: validate tools/duell_sounds.py and write build/gen/duell_sounds.h.

    tools/gen_duell_sounds.py build/gen/duell_sounds.h      (tools/build.py generate(), DUELL/gen_only.py)
    tools/gen_duell_sounds.py --check                       (validate and print the table only)

A sound is a SPARSE list of (parameter, value) pairs on top of INIT: the track parameters' defaults (params.c TP)
and the engine's EDIT defaults (eng_*.c .edit). The names an author writes are resolved here, from the sources:
  - the engine's EDIT labels (eng_*.c .edit: ANALOG WAVE DTN MIX NOIS CUT RES DRV KTR), or E1..E8;
  - the P_ ids of core.h without the P_ (ATK DEC SUS REL TRIM GLIDE VOICE CHOR DLY REV FTYPE E2FLT L2PIT ...);
  - the aliases in ALIAS below (ENV2 FLT, LFO2 RATE, ARP MODE, ...);
  - MOD1..MOD8: a matrix slot, (SRC, DST, AMT) with N_MSRC / N_MDST names (DST may also be an EDIT label: RES = E6).
Values: an int (range-checked against TP / the EDIT table), or a value name of that parameter (SAW, LP, LEG, UPDN, 1/16).
Errors (unknown name, value out of range, unknown value name, a parameter twice, a track-only parameter, MODW in the
matrix, a name over 12 characters, a bad category or engine, default indices not 0..n-1 per engine) stop the build.

End B AS VALUES (owner 2026-10-29: a pre-loaded patch carries its End B exactly like a saved patch, PT_VER 4): 'bend' {label: End B value} (only the values that differ from
the Original; the labels are bend_labels()'s: a P_ name without P_, E1..E8, "<group> <label>" for an extension slot), 'bpin' [labels] (the values set by hand: the marks),
'bfm' [65 FM6 bytes of End B] (FM6 only). They are packed into the End B block of the patch record (tools/endb.py = morph.c morph_bv_make's format) and written as
DS_ENDB / DS_ENDB_AT. The AMOUNT in the block is 'bamt' (the category's if absent). A sound with 'bend' has its End B from the block; one without keeps the seed (below).
End B by a seed (morph.c morph_rebase_part): 'bamt' (the AMOUNT %, default by category: CAT_BAMT) and 'bseed' (1..65535, chosen by
tests/sound_audit.c SOUND_BSEED=1 so End B keeps A's loudness and roughly its brightness; absent: the hash of (engine, idx)).

Output (firmware/src/sounds.c reads it): DS_BITS (the pairs as Huffman codes, DUELL 1.4; see emit), DS_SOUNDS (engine-major: sound k of engine e is
DS_SOUNDS[DS_ENG_AT[e] + k], k = its 'idx', the identity favourites, shadows and the End B seed use: append-only per
engine), DS_LIST (the browse order: category, then engine in ENGINE_ORDER, then name).
"""
import importlib.util
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"
sys.path.insert(0, str(Path(__file__).resolve().parent))
import endb                       # tools/endb.py: the End B block (the firmware's format)

ALIAS = {
    "ENV2 ATK": "E2ATK", "ENV2 DEC": "E2DEC", "ENV2 SUS": "E2SUS", "ENV2 REL": "E2REL",
    "ENV2 FLT": "E2FLT", "ENV2 SHP": "E2SHP",
    "AMP FLT": "ED_FLT", "AMP PIT": "ED_PIT", "AMP SHP": "ED_SHP",
    "LFO RATE": "LRATE", "LFO WAVE": "LWAVE", "LFO PHS": "LPHASE", "LFO FADE": "LFADE",
    "LFO TRIG": "LTRIG", "LFO POL": "LPOL", "LFO PIT": "LD_PIT", "LFO FLT": "LD_FLT", "LFO SHP": "LD_SHP", "LFO AMP": "LD_AMP",
    "LFO2 RATE": "L2RATE", "LFO2 WAVE": "L2WAVE", "LFO2 PHS": "L2PHASE", "LFO2 FADE": "L2FADE",
    "LFO2 SYNC": "L2SYNC", "LFO2 TRIG": "L2TRIG", "LFO2 POL": "L2POL",
    "LFO2 PIT": "L2PIT", "LFO2 FLT": "L2FLT", "LFO2 SHP": "L2SHP",
    "ARP MODE": "AMODE", "ARP RATE": "ARATE", "ARP OCT": "AOCT", "ARP GATE": "AGATE", "ARP SWING": "ASWING",
    "ARP PROB": "APROB", "ARP HOLD": "AHOLD", "ARP ORDER": "AORDER",
    "SAT": "DIST", "DST": "DIST", "CHO": "CHOR", "INSERT": "ITYPE", "INS A": "IA", "INS B": "IB", "INS C": "IC", "INS MIX": "IMIX",
    "UF CUT": "FREEA", "UF RES": "FREEB", "UF MODE": "FREEC", "UF SLOPE": "FREED",   # DUELL 0.2.9: the multimode filter's CUT (0..82, 82 open: the default), RES, MODE
                                                # (0 LP .. 64 BP .. 127 HP), SLOPE (1 12 dB, 2 24 dB), on PHASE LOFI VOICE WHEEL PHYS FM6 WAVE
    "STEREO SPRD": "SPRD", "REVERB": "REV",   # (GRAIN, retired in 0.2.9, had an EDIT label SPRD)
}
# a sound load leaves these to the track (ui.c param_kept), so a sound may not set them (0.2.19: nor the MIXER LEVEL, P_LEVEL: it is the player's);
# TRIM (the PATCH TRIM, its loudness), the arp (AMODE.. AORDER) and the chord keys (CHRD VOIC) are the exceptions: a default sound sets its trim
# and may lend the arp and the keys (ui.c ds_arp, ds_keys)
TRACK_ONLY = {"LEVEL", "PAN", "MUTE", "QUANT", "SLEN", "SDIV", "SSWING", "SGATE", "SQNT"}   # (DUELL 1.1, owner 2026-10-27: TRANS, the TRANSPOSE, is the sound's now: a sound may set it; ROOT and SCALE are the instrument's, no ids: 25 and 26 are the TWIN FILTER's RES 2 and DRIVE)
KEY_IDS = ["CHRD", "VOIC"]               # lent like the arp (ui.c ds_keys): a pad may set chord keys. No SCALE: the scale is the instrument's (core.h)
ARP_IDS = ["AMODE", "ARATE", "AOCT", "AGATE", "ASWING", "APROB", "AHOLD", "AORDER"]
CATS = ["BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER"]
MAX_PAIRS = 64
# a default sound's End B AMOUNT (%) by category (owner, 2026-10-11): conventional sounds move a little, pads (drones too)
# and effects more. A sound's own 'bamt' overrides it (by a small step, the reason in its recipe comment)
CAT_BAMT = {"BASS": 7, "KEYS": 11, "PLUCK": 11, "PERC": 11, "LEAD": 17, "PAD": 27, "FX": 31, "OTHER": 17}
NENG_TABLE = 16                   # DS_ENG_AT covers engine numbers 0..15 (favorites.c: 16 engines)


def die(msg):
    raise SystemExit(f"gen_duell_sounds: {msg}")


def strip_comments(s):
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S)
    return re.sub(r"//[^\n]*", " ", s)


def name_arrays(text):
    """static const char *const N_X[] = {"A", "B", ...}; -> {N_X: [..]} (0-terminated lists end at the 0)"""
    out = {}
    for m in re.finditer(r"static const char \*const (\w+)\[[^\]]*\]\s*=\s*\{(.*?)\};", text, re.S):
        body = strip_comments(m.group(2))
        if "#" in body:
            continue
        out[m.group(1)] = [x.replace("\\n", " ") for x in re.findall(r'"((?:[^"\\]|\\.)*)"', body)]   # (DUELL 1.1: a shown name may break at a line: SOFT\nCLIP is SOFT CLIP)
    return out


def parse_ids():
    core = strip_comments((SRC / "core.h").read_text())
    m = re.search(r"enum\s*\{\s*P_LEVEL\b(.*?)P_COUNT", core, re.S)
    if not m:
        die("core.h: the P_ enum not found")
    ids = ["P_LEVEL"] + re.findall(r"\b(P_\w+)\b", m.group(1))
    return {n: i for i, n in enumerate(ids)}


XW_BASE = 128           # ext.h: the extension slots' wide ids (a pair of a default sound names one as 128 + slot)
XGROUP = {"ROUTE": "TWIN", "LINK": "TWIN", "KTRK2": "TWIN", "ENV2": "TWIN", "LFO1": "TWIN", "LFO2": "TWIN",
          "SUBLVL": "SUB", "SUBOCT": "SUB", "SUBWAVE": "SUB", "DRIFT": "VOICE",   # (X9: SUB HARMONICS until 1.4, never played; ANALOG DRIFT since)
          "CYMODE": "CYCLE", "CYRISE": "CYCLE", "CYFALL": "CYCLE", "CYCURVE": "CYCLE", "CYSYNC": "CYCLE",
          # DUELL 1.1: the DEST cards, the LFO LEVELs (ext.h X15..X26; X27 is STRUM, item 144: a chord-key setting, no default sound sets it)
          "ESAT": "AMPENV", "E2BLD": "FILTERENV", "E2DRV": "FILTERENV", "E2RES": "FILTERENV",
          "CYCUT2": "CYCLE", "CYPAN": "CYCLE", "CYPIT": "CYCLE", "L2RES2": "LFO2", "L2FMODE": "LFO2", "L2BLD": "LFO2",
          "LFO1LVL": "LFO1", "LFO2LVL": "LFO2",
          "STRUM": "CHORD"}       # (item 144: X27, the CHORD page's STRUM; no default sound sets it)


def parse_xtp(names):
    """ext.h X_* enum and params.c XTP[]: {name: (wide id, label, lo, hi, default, names)} for each extension slot. A default sound writes a slot as
    its enum name (X_SUBLVL), as "<group> <label>" (TWIN LINK, SUB LEVEL, SUB WAVE, CYCLE MODE, CYCLE SYNC ..) or, when no other name takes it, as the label (LINK, KTRK2, RISE)"""
    ext = strip_comments((SRC / "ext.h").read_text())
    m = re.search(r"enum\s*\{\s*(X_ROUTE.*?)\}", ext, re.S)
    if not m:
        die("ext.h: the X_ enum not found")
    slots = re.findall(r"\b(X_\w+)\b", m.group(1))
    text = (SRC / "params.c").read_text()
    body = text[text.index("static const param_desc_t XTP[NX]"):]
    body = body[:body.index("\n};")]
    out = {}
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*PD\(\"([^\"]*)\",\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\)", body):
        k = slots.index(m.group(1))
        out[m.group(1)] = (XW_BASE + k, m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*PE\(\"([^\"]*)\",\s*(\w+),\s*(-?\d+)\)", body):
        k = slots.index(m.group(1))
        n = names[m.group(3)]
        out[m.group(1)] = (XW_BASE + k, m.group(2), 0, len(n) - 1, int(m.group(4)), n)
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*\{\"([^\"]*)\",\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),", body):   # the brace form (none today; the KEY OFFSET had it)
        k = slots.index(m.group(1))
        out[m.group(1)] = (XW_BASE + k, m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    if len(out) != len(XGROUP):
        die(f"params.c XTP[]: {len(out)} slots read, {len(XGROUP)} expected")
    return out


def xtp_names(xtp):
    """every spelling of a slot -> its enum name"""
    out = {}
    for xn, (wid, label, lo, hi, df, nl) in xtp.items():
        grp = XGROUP[xn[2:]]
        out[xn] = xn
        out[f"{grp} {label}"] = xn
        out.setdefault(label, xn)
    return out


def parse_tp(ids):
    """params.c TP[]: {P_id: (label, lo, hi, default, names or None)}"""
    text = (SRC / "params.c").read_text()
    names = name_arrays(text)
    tp = {}
    body = text[text.index("static const param_desc_t TP[P_COUNT]"):]
    body = body[:body.index("\n};")]
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*PD\(\"([^\"]*)\",\s*\w+,\s*(-?\w+),\s*(-?\w+),\s*(-?\w+)\)", body):
        def num(x):
            try:
                return int(x)
            except ValueError:
                return {"NSTEP": 64, "UF_STEPS": 82, "UF_HP": 127}.get(x)
        tp[m.group(1)] = (m.group(2), num(m.group(3)), num(m.group(4)), num(m.group(5)), None)
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*PE\(\"([^\"]*)\",\s*(\w+),\s*(-?\d+)\)", body):
        n = names[m.group(3)]
        tp[m.group(1)] = (m.group(2), 0, len(n) - 1, int(m.group(4)), n)
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*\{\"([^\"]*)\",\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),", body):
        tp[m.group(1)] = (m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    for k in range(1, 9):
        tp[f"P_M{k}SRC"] = (f"SRC{k}", 0, len(names["N_MSRC"]) - 1, 0, names["N_MSRC"])
        tp[f"P_M{k}DST"] = (f"DST{k}", 0, len(names["N_MDST"]) - 1, 0, names["N_MDST"])
        tp[f"P_M{k}AMT"] = (f"AMT{k}", -64, 63, 0, None)
    return tp, names


def parse_engines():
    """engines.c ENGINES[] and ENGINE_ORDER, the eng_*.c tables: {index: {name, edit: [(label, lo, hi, def, names)]}}"""
    etext = (SRC / "engines.c").read_text()
    block = etext[etext.index("ENGINES[NENGINES] = {"):]
    block = block[:block.index("};")]
    sym = {}
    for m in re.finditer(r"&ENG_(\w+),\s*/\*\s*(\d+)", block):
        sym.setdefault(int(m.group(2)), []).append(m.group(1))
    ob = etext[etext.index("ENGINE_ORDER[NENG_SHOWN] = {"):]
    ob = strip_comments(ob[ob.index("{") + 1:ob.index("};")])
    order = [int(x) for x in re.findall(r"^\s*([\d, ]+)", ob, re.M) for x in re.findall(r"\d+", x)]
    tables = {}
    for f in sorted(SRC.glob("eng_*.c")):
        text = f.read_text()
        arrays = name_arrays(text)
        for m in re.finditer(r"static const engine_t ENG_(\w+)\s*=\s*\{(.*?)\n\};", text, re.S):
            b = m.group(2)
            nm = re.search(r"\.name\s*=\s*\"([^\"]+)\"", b)
            ed = b[b.index(".edit"):] if ".edit" in b else ""
            rows = []
            for r in re.finditer(r"\{\"([^\"]*)\",\s*(F_\w+),\s*([^,]+),\s*([^,]+),\s*([^,]+),\s*(\w+)", ed):
                lab, lo, hi, df, nl = r.group(1), r.group(3).strip(), r.group(4).strip(), r.group(5).strip(), r.group(6)
                nlist = arrays.get(nl) if nl != "0" else None

                def num(x):
                    try:
                        return int(x)
                    except ValueError:
                        return None
                lo_, hi_, df_ = num(lo), num(hi), num(df)
                if hi_ is None and nlist:
                    hi_ = len(nlist) - 1
                rows.append((lab, lo_, hi_, df_, nlist))
                if len(rows) == 8:
                    break
            tables[m.group(1)] = {"name": nm.group(1) if nm else m.group(1), "edit": rows}
    engines = {}
    for idx, syms in sym.items():
        for s in syms:
            if s in tables:
                engines[idx] = tables[s]
                break
    return engines, order


def parse_cats():
    text = strip_comments((SRC / "category.c").read_text())
    m = re.search(r"enum\s*\{\s*(CAT_NONE.*?)\}", text, re.S)
    lst = [x.strip() for x in m.group(1).split(",") if x.strip()]
    return {n[4:]: i for i, n in enumerate(lst) if n != "CAT_N"}


def bend_labels(ids, xtp):
    """{wide id: label} of every wide value End B can differ in (not endb.MBV_NEVER): the P_ name without P_, E1..E8 for the engine's EDIT values,
    "<group> <label>" for an extension slot (the spelling a sound's 'p' uses). Two wide ids with one label stop the build"""
    out = {}
    for n, i in ids.items():
        if i < endb.E0 and i not in endb.MBV_NEVER and n != "P_COUNT":
            out[i] = n[2:]
    for k in range(8):
        out[endb.E0 + k] = "E%d" % (k + 1)
    for xn, (wid, label, *_r) in xtp.items():
        if wid not in endb.MBV_NEVER:
            out[wid] = "%s %s" % (XGROUP[xn[2:]], label)
    if len(set(out.values())) != len(out):
        die("bend labels: two wide values with one label")
    return out


def load_data(path):
    spec = importlib.util.spec_from_file_location("duell_sounds", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def with_owner(sounds, path=None):
    """DUELL 0.2.24: the owner's own edits of default sounds (docs/OWNER_REFINE.md). tools/owner_sounds.py, written by
    tools/import_owner_edits.py from what his unit saved, holds OWNER_SOUNDS: sound dicts in duell_sounds.py's form; each replaces the
    sound of the same (engine, idx) here, whole (its name, category, every value, End B). duell_sounds.py keeps the recipes; the
    overlay is what the build sounds like. Absent: the list as it is. The result is what every consumer of the default list sees."""
    path = path or Path(__file__).resolve().parent / "owner_sounds.py"
    if not path.exists():
        return list(sounds)
    own = load_data(path).OWNER_SOUNDS
    by = {(s["engine"], s["idx"]): s for s in sounds}
    out = list(sounds)
    for o in own:
        key = (o.get("engine"), o.get("idx"))
        if key not in by:
            die(f"owner_sounds.py: {o.get('name', '?')}: no default sound {key} to replace")
        out[out.index(by[key])] = o
    return out


def resolve_value(where, label, v, lo, hi, names):
    if isinstance(v, bool):
        v = int(v)
    if isinstance(v, str):
        if not names or v not in names:
            die(f"{where}: {label}: no value named {v!r}" + (f" (one of {', '.join(names)})" if names else ""))
        v = names.index(v)
    if not isinstance(v, int):
        die(f"{where}: {label}: value {v!r} is not an int or a value name")
    if lo is None or hi is None:
        die(f"{where}: {label}: the range could not be read from the sources: cannot validate")
    if not lo <= v <= hi:
        die(f"{where}: {label}: {v} out of range {lo}..{hi}")
    if not -128 <= v <= 127:
        die(f"{where}: {label}: {v} does not fit a byte")
    return v


def build(data):
    ids = parse_ids()
    tp, names = parse_tp(ids)
    xtp = parse_xtp(names)
    xnames = xtp_names(xtp)
    engines, order = parse_engines()
    cats = parse_cats()
    eng_by_name = {e["name"]: i for i, e in engines.items()}
    wlabel = bend_labels(ids, xtp)
    wof = {v: k for k, v in wlabel.items()}
    hidden = set()   # (DUELL 0.2.14: DRUM and DIGITAL are retired engines with no name here, so no sound can name them)
    sounds = []
    seen = {}
    for n, s in enumerate(data.SOUNDS if getattr(data, "NO_OWNER", False) else with_owner(data.SOUNDS)):
        where = f"sound {n} ({s.get('name', '?')})"
        for key in ("engine", "idx", "name", "cat", "p"):
            if key not in s:
                die(f"{where}: no '{key}'")
        unknown = set(s) - {"engine", "idx", "name", "cat", "p", "mono", "recipe", "bamt", "bseed", "bend", "bpin", "bfm"}
        if unknown:
            die(f"{where}: unknown keys {sorted(unknown)}")
        name = s["name"]
        if not 0 < len(name) <= 12 or not all(32 <= ord(c) < 127 for c in name) or '"' in name or "\\" in name:
            die(f"{where}: the name must be 1..12 plain characters")
        if s["engine"] not in eng_by_name or s["engine"] in hidden:
            die(f"{where}: engine {s['engine']!r} unknown or hidden ({', '.join(sorted(eng_by_name))})")
        e = eng_by_name[s["engine"]]
        if s["cat"] not in CATS:
            die(f"{where}: category {s['cat']!r} not one of {CATS}")
        edit = engines[e]["edit"]
        if len(edit) != 8:
            die(f"{where}: {s['engine']}'s EDIT table could not be read (8 rows)")
        elabels = {r[0]: k for k, r in enumerate(edit)}
        for k, r in enumerate(edit):              # "WAVE 1" / "WAVE 2" on the unit: the sound data keeps writing WAVE / WAVE2 (VOWL / VOWL2)
            if " " in r[0] and r[0][-2:] in (" 1", " 2"):
                elabels.setdefault(r[0].replace(" ", ""), k)
                if r[0].endswith(" 1"):
                    elabels.setdefault(r[0][:-2], k)
        pairs = {}

        def put(pid, v, label):
            if pid in pairs:
                die(f"{where}: {label} set twice")
            pairs[pid] = v

        for label, v in s["p"].items():
            m = re.fullmatch(r"MOD([1-8])", label)
            if m:
                k = int(m.group(1))
                if not (isinstance(v, tuple) and len(v) == 3):
                    die(f"{where}: {label} must be (SRC, DST, AMT)")
                src, dst, amt = v
                if src == "MODW":
                    die(f"{where}: {label}: MODW moves the MORPH fader now: no MODW routes in default sounds")
                if isinstance(dst, str) and dst not in names["N_MDST"] and dst in elabels:   # (CUT SHP ...: the matrix's own)
                    dst = f"E{elabels[dst] + 1}"
                put(ids[f"P_M{k}SRC"], resolve_value(where, label + " SRC", src, *tp[f"P_M{k}SRC"][1:3],
                                                     names["N_MSRC"]), label)
                put(ids[f"P_M{k}DST"], resolve_value(where, label + " DST", dst, *tp[f"P_M{k}DST"][1:3],
                                                     names["N_MDST"]), label)
                put(ids[f"P_M{k}AMT"], resolve_value(where, label + " AMT", amt, -64, 63, None), label)
                continue
            em = re.fullmatch(r"E([1-8])", label)
            if label in elabels or em:
                k = elabels[label] if label in elabels else int(em.group(1)) - 1
                if label in elabels and (label in ALIAS or f"P_{label}" in ids):
                    die(f"{where}: {label!r} is both an EDIT label and a track parameter: write E{k + 1}")
                lab, lo, hi, df, nl = edit[k]
                put(ids["P_E0"] + k, resolve_value(where, label, v, lo, hi, nl), label)
                continue
            if label in xnames and not (f"P_{ALIAS.get(label, label)}" in ids or label in elabels):   # an extension slot (ext.h): wide id 128 + slot
                wid, xl, lo, hi, df, nl = xtp[xnames[label]]
                put(wid, resolve_value(where, label, v, lo, hi, nl), label)
                continue
            pname = "P_" + ALIAS.get(label, label)
            if pname not in ids or pname.startswith("P_E") and re.fullmatch(r"P_E\d", pname):
                die(f"{where}: unknown parameter {label!r}")
            if pname not in tp or tp[pname][1] == tp[pname][2] == 0 and tp[pname][0] == "-":
                die(f"{where}: {label!r} is a free / retired id")
            if pname[2:] in TRACK_ONLY:
                die(f"{where}: {label!r} belongs to the track (ui.c param_kept): a sound does not set it")
            lab, lo, hi, df, nl = tp[pname]
            put(ids[pname], resolve_value(where, label, v, lo, hi, nl), label)
        if s.get("mono"):
            vid = ids["P_VOICE"]
            if vid not in pairs:
                pairs[vid] = names["N_VOICE"].index("LEG")      # as the old presets' mono flag: LEGATO
        if (s["cat"] in ("BASS", "PERC") or "KICK" in name) and ids["P_KTRK"] not in pairs:
            pairs[ids["P_KTRK"]] = 0       # 0.2.22: KEY TRK defaults to +51 %; a bass, kick or percussion hit must not close its low notes: explicit 0
        # 0.2.24 (owner): the matrix stays PACKED: a sound's used slots (SRC not OFF) move up in their order, the rest is left out
        # (sound-identical: the firmware sums the slots in slot order; it packs a sound with gaps as it loads anyway, mod.c mod_compact)
        slots = []
        for k in range(1, 9):
            ks, kd, ka = ids[f"P_M{k}SRC"], ids[f"P_M{k}DST"], ids[f"P_M{k}AMT"]
            if pairs.get(ks, 0):
                slots.append((pairs[ks], pairs.get(kd), pairs.get(ka)))
            for i in (ks, kd, ka):
                pairs.pop(i, None)
        for i, (src, dst, amt) in enumerate(slots):
            k = i + 1
            pairs[ids[f"P_M{k}SRC"]] = src
            if dst is not None:
                pairs[ids[f"P_M{k}DST"]] = dst
            if amt is not None:
                pairs[ids[f"P_M{k}AMT"]] = amt
        if len(pairs) > MAX_PAIRS:
            die(f"{where}: {len(pairs)} pairs, at most {MAX_PAIRS}")
        idx = s["idx"]
        key = (e, idx)
        if key in seen:
            die(f"{where}: {s['engine']} idx {idx} also used by {seen[key]}")
        seen[key] = name
        arp = any(ids["P_" + a] in pairs for a in ARP_IDS)
        keys = any(ids["P_" + a] in pairs for a in KEY_IDS)
        bamt, bseed = s.get("bamt", CAT_BAMT[s["cat"]]), s.get("bseed", 0)
        if not isinstance(bamt, int) or isinstance(bamt, bool) or not (0 <= bamt <= 100 if "bend" in s else 1 <= bamt <= 40):
            die(f"{where}: bamt {bamt!r}: the End B AMOUNT is 1..40 (%); 0..100 for a sound with 'bend' (its block holds the knob exactly)")
        if not isinstance(bseed, int) or isinstance(bseed, bool) or not 0 <= bseed <= 65535:
            die(f"{where}: bseed {bseed!r}: 1..65535 (0 / absent: the hash of (engine, idx))")
        block = None
        if "bend" in s or "bpin" in s or "bfm" in s:
            if "bend" not in s:
                die(f"{where}: 'bpin' / 'bfm' need 'bend' (use bend={{}} for no differing value)")
            vals = {}
            for label, v in s["bend"].items():
                if label not in wof:
                    die(f"{where}: bend: unknown or never-differing value {label!r}")
                w = wof[label]
                lo, hi = endb.rng(e, w)
                if isinstance(v, bool) or not isinstance(v, int) or not lo <= v <= hi:
                    die(f"{where}: bend: {label}: {v!r} is not an int in {lo}..{hi}")
                vals[w] = v
            marks = []
            for label in s.get("bpin", []):
                if label not in wof:
                    die(f"{where}: bpin: unknown value {label!r}")
                marks.append(wof[label])
            fm = s.get("bfm")
            try:
                block = endb.encode(e, bamt + 1, vals, None, marks, fm)   # (no Original here: the firmware adds routes at a load, mod.c; tools/convert_endb.py checks against the firmware's own)
            except ValueError as x:
                die(f"{where}: {x}")
        sounds.append({"e": e, "idx": idx, "name": name, "cat": s["cat"], "mono": bool(s.get("mono")), "arp": arp,
                       "keys": keys, "pairs": sorted(pairs.items()), "recipe": s.get("recipe", ""), "bamt": bamt,
                       "bseed": bseed, "endb": block})
    for e in {x["e"] for x in sounds}:
        got = sorted(x["idx"] for x in sounds if x["e"] == e)
        if got != list(range(len(got))):
            die(f"{engines[e]['name']}: default idx must be 0..{len(got) - 1} (append-only), got {got}")
    if len(sounds) > 255:
        die("more than 255 sounds: widen DS_LIST / DS_ENG_AT")
    sounds.sort(key=lambda x: (x["e"], x["idx"]))
    rank = {e: i for i, e in enumerate(order)}
    lst = sorted(range(len(sounds)), key=lambda g: (CATS.index(sounds[g]["cat"]), rank.get(sounds[g]["e"], 99),
                                                    sounds[g]["name"]))
    idname = {v: k for k, v in ids.items()}
    for xn, (wid, *_rest) in xtp.items():
        idname[wid] = f"XW_BASE + {xn}"
    return sounds, lst, engines, cats, idname


def huff_lengths(freq):
    """code lengths of a Huffman code for {symbol: count} (deterministic: ties by symbol)"""
    import heapq
    if len(freq) == 1:
        return {next(iter(freq)): 1}
    h = [(c, (s,), [s]) for s, c in sorted(freq.items())]
    heapq.heapify(h)
    ln = {s: 0 for s in freq}
    while len(h) > 1:
        a, b = heapq.heappop(h), heapq.heappop(h)
        for s in a[2] + b[2]:
            ln[s] += 1
        heapq.heappush(h, (a[0] + b[0], min(a[1], b[1]), a[2] + b[2]))
    return ln


def canon(freq):
    """canonical code {symbol: (code, length)} and its tables: count per length (index 0 unused), symbols by (length, symbol)"""
    ln = huff_lengths(freq)
    maxl = max(ln.values())
    if maxl > 24:
        raise SystemExit("gen_duell_sounds: a pair code longer than 24 bits")
    cnt = [0] * (maxl + 1)
    for v in ln.values():
        cnt[v] += 1
    sym = sorted(freq, key=lambda s: (ln[s], s))
    code, out, prev, c = {}, sym, 0, 0
    for s in sym:
        c <<= ln[s] - prev
        prev = ln[s]
        code[s] = (c, ln[s])
        c += 1
    return code, (cnt, out)


def pack_pairs(sounds):
    """the pairs as one bit stream (see emit): sets s["at"] to each sound's first bit; returns the bits and the two code tables"""
    fd, fv = {}, {}
    for s in sounds:
        prev = -1
        for i, v in s["pairs"]:
            if i <= prev or not 0 <= i <= 255 or not -128 <= v <= 127:
                raise SystemExit(f"gen_duell_sounds: {s['name']}: pairs not in ascending id order or out of range")
            fd[i - prev] = fd.get(i - prev, 0) + 1
            fv[v & 255] = fv.get(v & 255, 0) + 1
            prev = i
    if not fd:
        fd, fv = {1: 1}, {0: 1}
    cd, td = canon(fd)
    cv, tv = canon(fv)
    bits = []
    for s in sounds:
        s["at"] = len(bits)
        prev = -1
        for i, v in s["pairs"]:
            for c, n in (cd[i - prev], cv[v & 255]):
                bits += [(c >> (n - 1 - k)) & 1 for k in range(n)]
            prev = i
    if len(bits) > 65535:
        raise SystemExit("gen_duell_sounds: the pair stream is over 65535 bits (DS_SOUNDS .at is 16 bits)")
    return bits, {"HD": td, "HV": tv}


def emit(path, sounds, lst, engines, cats, idname):
    L = ["/* generated by tools/gen_duell_sounds.py from tools/duell_sounds.py: DUELL's default sounds (read by",
         " * firmware/src/sounds.c). Do not edit: edit tools/duell_sounds.py */", "#pragma once", "",
         f"#define DS_N {len(sounds)}u", f"#define DS_NENG {NENG_TABLE}u"]
    npairs = sum(len(s["pairs"]) for s in sounds)
    bits, tabs = pack_pairs(sounds)
    L += [f"#define DS_NPAIRS {npairs}u", "",
          "/* the pairs of every sound as one bit stream (DUELL 1.4, to free flash: about 4 KB less than 2 bytes a pair):",
          " * per pair, by ascending id, two canonical Huffman codes: the id's step from the pair before (the first from -1),",
          " * then the value (its byte). Bits are read from bit 0 of each byte up; a code's bits come first bit first.",
          " * DS_SOUNDS[g].at is the bit where sound g's pairs start. Read: sounds.c ds_pair_next. */"]
    for nm, (cnt, sym) in tabs.items():
        L += [f"#define DS_{nm}_MAXL {len(cnt) - 1}u",
              f"static const uint8_t DS_{nm}_CNT[{len(cnt)}] = {{" + ", ".join(map(str, cnt)) + "};",
              f"static const uint8_t DS_{nm}_SYM[{len(sym)}] = {{" + ", ".join(map(str, sym)) + "};"]
    nb = (len(bits) + 7) // 8
    data = bytes(sum(bits[8 * i + j] << j for j in range(8) if 8 * i + j < len(bits)) for i in range(nb))
    L += [f"#define DS_NBITS {len(bits)}u", f"static const uint8_t DS_BITS[{max(nb, 1)}u] = {{"]
    for i in range(0, nb, 24):
        L.append("    " + ", ".join(map(str, data[i:i + 24])) + ",")
    if not nb:
        L.append("    0")
    L += ["};", "", "/* engine-major: sound k of engine e = DS_SOUNDS[DS_ENG_AT[e] + k] (k: the default index) */",
          "static const ds_sound_t DS_SOUNDS[DS_N ? DS_N : 1u] = {"]
    for s in sounds:
        fl = " | ".join(f for f, on in (("DSF_MONO", s["mono"]), ("DSF_ARP", s["arp"]), ("DSF_KEYS", s["keys"])) if on) or "0"
        L.append(f"    {{\"{s['name']}\", {s['e']}, {cats[s['cat']]}, {fl}, {len(s['pairs'])}, {s['bamt']}, {s['at']}, "
                 f"{s['bseed']}u}},"
                 f"   /* {s['cat']}; {s['recipe']} */")
    L += ["};"]
    L += ["", "/* End B as exact values (tools/endb.py = morph.c's End B block, MBV, as a patch record carries it): DS_ENDB_AT[g]..DS_ENDB_AT[g + 1] are sound g's block bytes",
          " * in DS_ENDB (g = its DS_SOUNDS index); equal = the sound has no block (its End B is rolled from its seed). Load: morph.c morph_bv_load. */"]
    at, offs, flat = 0, [], []
    for s in sounds:
        offs.append(at)
        if s["endb"]:
            flat += list(s["endb"])
            at += len(s["endb"])
    offs.append(at)
    L += [f"#define DS_NENDB {at}u", f"static const uint8_t DS_ENDB[DS_NENDB ? DS_NENDB : 1u] = {{"]
    for i in range(0, len(flat), 24):
        L.append("    " + ", ".join(map(str, flat[i:i + 24])) + ",")
    if not flat:
        L.append("    0")
    L += ["};", f"static const uint16_t DS_ENDB_AT[DS_N + 1u] = {{" + ", ".join(map(str, offs)) + "};", ""]
    eng_at = [sum(1 for s in sounds if s["e"] < e) for e in range(NENG_TABLE + 1)]
    L += ["static const uint8_t DS_ENG_AT[DS_NENG + 1u] = {" + ", ".join(map(str, eng_at)) + "};",
          "/* the browse order (BASS LEAD PAD PLUCK KEYS FX OTHER; within one by ENGINE_ORDER, then name): DS_SOUNDS indices */",
          "static const uint8_t DS_LIST[DS_N ? DS_N : 1u] = {" + ", ".join(map(str, lst)) + "};", ""]
    Path(path).write_text("\n".join(L))
    return npairs, nb


def table(sounds, lst, engines):
    print(f"{'#':>3} {'NAME':<13}{'CAT':<6} {'ENGINE':<7}{'IDX':>4} {'PAIRS':>5}  ARP MONO BAMT BSEED")
    for n, g in enumerate(lst):
        s = sounds[g]
        print(f"{n + 1:>3} {s['name']:<13}{s['cat']:<6} {engines[s['e']]['name']:<7}{s['idx']:>4} {len(s['pairs']):>5}"
              f"  {'ON ' if s['arp'] else '-  '} {'Y' if s['mono'] else '-'}    {s['bamt']:>4} {s['bseed'] or 'hash':>5}")


def main(argv):
    data = load_data(Path(__file__).resolve().parent / "duell_sounds.py")
    sounds, lst, engines, cats, idname = build(data)
    if len(argv) > 1 and argv[1] != "--check":
        n, nb = emit(argv[1], sounds, lst, engines, cats, idname)
        size = nb + len(sounds) * (12 + 4) + sum(len(s["name"]) + 1 for s in sounds) + NENG_TABLE + 1
        print(f"gen_duell_sounds: {len(sounds)} sounds, {n} pairs in {nb} B, ~{size} B flash -> {argv[1]}")
    else:
        table(sounds, lst, engines)


if __name__ == "__main__":
    main(sys.argv)
