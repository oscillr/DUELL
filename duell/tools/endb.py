# SPDX-License-Identifier: GPL-3.0-only
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LAYOUT = json.loads((ROOT / "web" / "editor" / "layout.json").read_text())
E0 = LAYOUT["P_E0"]
HDR, PIN_BYTES, FM_N, FM_BYTES = 22, 20, 65, 57
FM6_ENGINE = next(i for i, e in enumerate(LAYOUT["ENG"]) if e["name"] == "FM6")
MBV_NEVER = {0, 5, 21, 22, 23, 24, 29, 30, 31, 32, 40, 81, 82, 86, 94, 105, 111, 112, 115, 116, 117, 118, 149, 153, 154, 155, 157, 158}

WV_LTE, TRIGS, EACH = 159, (92, 84), 2

def lte(get):
    return sum((get(w) == EACH) << i for i, w in enumerate(TRIGS))

def wid_ok(w):
    return 0 <= w < 127 or 128 <= w < 159

def rng(eng, w):
    if w in TRIGS:
        return 0, 1
    if w == WV_LTE:
        return 0, 3
    if w == 24:
        return 0, 1
    d = LAYOUT["XTP"][w - 128] if w >= 128 else LAYOUT["ENG"][eng]["edit"][w - E0] if w >= E0 else LAYOUT["TP"][w]
    return d["min"], d["max"]

def val_rng(eng, w):
    lo, hi = rng(eng, w)
    return (lo, EACH) if w in TRIGS else (lo, hi)

def bits(eng, w):
    lo, hi = rng(eng, w)
    n, b = hi - lo + 1, 0
    while b < 16 and (1 << b) < n:
        b += 1
    return b

def get_bits(b, at, n):
    v = 0
    for i in range(n):
        v |= (b[(at + i) >> 3] >> ((at + i) & 7) & 1) << i
    return v, at + n

def put_bits(buf, at, v, n):
    for i in range(n):
        if v >> i & 1:
            buf[(at + i) >> 3] |= 1 << ((at + i) & 7)
    return at + n

def code(eng, w, v):
    if w in TRIGS:
        return v & 1
    lo, hi = rng(eng, w)
    return min(max(v, lo), hi) - lo

def decode(b, eng, base=None):
    b = bytes(b)
    if len(b) < HDR or b[0] & ~3 or b[1] > 101 or (b[0] & 2 and eng != FM6_ENGINE):
        raise ValueError("no End B block")
    vals, at = {}, HDR * 8
    for w in range(160):
        if b[2 + (w >> 3)] >> (w & 7) & 1:
            if (not wid_ok(w) and w != WV_LTE) or w in MBV_NEVER:
                raise ValueError("End B block: a bit on wide id %d" % w)
            c, at = get_bits(b, at, bits(eng, w))
            lo, hi = rng(eng, w)
            if w == WV_LTE:
                for i, t in enumerate(TRIGS):
                    if c >> i & 1:
                        vals[t] = EACH
                    elif base and base.get(t) == EACH:
                        vals.setdefault(t, 0)
            else:
                vals[w] = min(lo + c, hi)
    at = (at + 7) & ~7
    marks, fm = [], None
    if b[0] & 1:
        for w in range(160):
            if b[at // 8 + (w >> 3)] >> (w & 7) & 1:
                if not wid_ok(w):
                    raise ValueError("End B block: a mark on wide id %d" % w)
                marks.append(w)
        at += PIN_BYTES * 8
    if b[0] & 2:
        fm = []
        for _ in range(FM_N):
            v, at = get_bits(b, at, 7)
            if v > 99:
                raise ValueError("End B block: an FM6 byte over 99")
            fm.append(v)
    size = (at + 7) // 8
    if size > len(b):
        raise ValueError("End B block: cut short")
    return dict(amt=b[1], vals=vals, marks=marks, fm=fm, size=size)

def encode(eng, amt, vals, ref, marks=(), fm=None, base=None):
    out = bytearray(HDR + 97 + PIN_BYTES + FM_BYTES)
    out[1] = amt
    for w in sorted(vals):
        if not wid_ok(w) or w in MBV_NEVER:
            raise ValueError("End B: wide id %d never differs between the ends" % w)
        if ref is not None and w in TRIGS and (vals[w] == EACH) != (ref[w] == EACH):
            pass
        elif ref is not None and code(eng, w, vals[w]) == code(eng, w, ref[w]):
            raise ValueError("End B: wide id %d equals the Original" % w)
    org = ref if ref is not None else base or {}
    stored = [w for w in sorted(vals) if w not in TRIGS or ref is None and w not in org or code(eng, w, vals[w]) != code(eng, w, org[w])]
    for w in stored:
        out[2 + (w >> 3)] |= 1 << (w & 7)
    at = HDR * 8
    for w in stored:
        at = put_bits(out, at, code(eng, w, vals[w]), bits(eng, w))
    each = lte(lambda t: vals.get(t, org.get(t)))
    if each != lte(org.get):
        out[2 + (WV_LTE >> 3)] |= 1 << (WV_LTE & 7)
        at = put_bits(out, at, each, 2)
    at = (at + 7) & ~7
    if marks:
        out[0] |= 1
        for w in marks:
            out[at // 8 + (w >> 3)] |= 1 << (w & 7)
        at += PIN_BYTES * 8
    if fm is not None:
        if eng != FM6_ENGINE or len(fm) != FM_N or any(not 0 <= v <= 99 for v in fm):
            raise ValueError("End B: the FM6 bytes are 65 values 0..99, FM6 only")
        out[0] |= 2
        for v in fm:
            at = put_bits(out, at, v, 7)
    return bytes(out[:(at + 7) // 8])

def wrap_items(items, ind=12, width=150):
    lines, cur = [], ""
    for it in items:
        if cur and len(cur) + len(it) + 2 + ind > width:
            lines.append(cur.rstrip())
            cur = ""
        cur += it + ", "
    if cur:
        lines.append(cur.rstrip())
    return "\n".join(" " * ind + l for l in lines)

def sound_kwargs(bend, marks, fm):
    kw = ["bend={\n" + wrap_items(["%r: %d" % (k, v) for k, v in bend.items()]) + "\n         }" if bend else "bend={}"]
    if marks:
        kw.append("bpin=%r" % list(marks))
    if fm is not None:
        kw.append("bfm=[\n" + wrap_items([str(v) for v in fm]) + "\n         ]")
    return kw
