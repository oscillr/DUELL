# SPDX-License-Identifier: GPL-3.0-only
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LAYOUT = json.loads((ROOT / "web" / "editor" / "layout.json").read_text())
E0 = LAYOUT["P_E0"]
HDR, FM_N, FM_BYTES = 2, 65, 57
WIDE = 128 + LAYOUT["NX"]
FM6_ENGINE = next(i for i, e in enumerate(LAYOUT["ENG"]) if e["name"] == "FM6")
MBV_NEVER = {0, 5, 21, 22, 23, 24, 29, 30, 31, 32, 40, 81, 82, 86, 94, 105, 111, 112, 115, 116, 117, 118, 149, 153, 154, 155, 157, 158}

WV_LTE, TRIGS, EACH = 159, (92, 84), 2

W_UNI, UNI_4X, W_VOICE, VOICE_OLD = 158, 4, 37, 3

def val_of(w, lo, hi, c):
    if w == W_UNI:
        return c or UNI_4X
    if w == W_VOICE and c == VOICE_OLD:
        return 1
    return min(lo + c, hi)

RES_T = [0, 15, 43, 80, 125, 176, 234, 297, 366, 439, 517, 599, 685, 776, 870, 968, 1071, 1176, 1285, 1397, 1513, 1632, 1754, 1879, 2007, 2138, 2272, 2409, 2549, 2691, 2836, 2984, 3135]
RES_IDS = ((46, 48, lambda slope: int(slope == 2)), (25, 43, lambda typ: 3 if typ >= 5 else 2))

def res_k(r, s24):
    d = min(max(32512 - r, 0), 32512)
    q = d * 258 >> 10
    i = q >> 8
    k = RES_T[i] + ((RES_T[i + 1] - RES_T[i]) * (q & 255) >> 8) if s24 else (d * d >> 14) * 8322 >> 16
    return k - ((975 - d) * 42 >> 10) if d < 975 else k

def res_new(v, law):
    if v <= 0 or law == 3:
        return v
    k = 3135 - (v * 2731 >> 7) if law == 1 else 8192 - v * (7168 if law else 7600) // 127
    return min(range(128), key=lambda i: abs(res_k(i * 256, law == 1) - k))

def res_convert(eng, values, mb):
    d = decode(mb, eng, values) if mb else None
    end = d["vals"] if d else {}
    was = dict(values)
    for rid, sw, law in RES_IDS:
        values[rid] = res_new(values[rid], law(was[sw]))
        if d:
            v = res_new(end.get(rid, was[rid]), law(end.get(sw, was[sw])))
            end.pop(rid, None)
            if v != values[rid]:
                end[rid] = v
    return encode(eng, d["amt"], end, None, d["marks"], d["fm"], values) if d else None

def lte(get):
    return sum((get(w) == EACH) << i for i, w in enumerate(TRIGS))

def wid_ok(w):
    return 0 <= w < 127 or 128 <= w < WIDE and w != WV_LTE

ANALOG_ONLY = range(160, 165)
PATCH, MULTI, ENDB, PINS = range(4)

def has(eng, w, l):
    if w == WV_LTE:
        return l != PINS
    if not wid_ok(w) or w in ANALOG_ONLY and eng != 0:
        return False
    if l >= ENDB:
        return w not in MBV_NEVER
    return (w != 0 or l == MULTI) and w not in (5, 115, 116, 117, 118)

def listed(eng, l):
    return [w for w in range(WIDE) if has(eng, w, l)]

def get_list(b, at, eng, l):
    ws, n = listed(eng, l), 0
    p = at + (len(ws) + 7) // 8 * 8
    if p > len(b) * 8 or any(b[(at + k) >> 3] >> (k & 7) & 1 for k in range(len(ws), (len(ws) + 7) & ~7)):
        raise ValueError("a list cut short or with a bit past its end")
    on, out = [w for k, w in enumerate(ws) if b[(at + k) >> 3] >> (k & 7) & 1], []
    if l == PINS:
        return [(w, 1) for w in on], p
    if p + sum(bits(eng, w) for w in on) > len(b) * 8:
        raise ValueError("a list's values cut short")
    for w in on:
        c, p = get_bits(b, p, bits(eng, w))
        out.append((w, c))
    return out, (p + 7) & ~7

def put_list(eng, l, codes):
    ws = listed(eng, l)
    at = (len(ws) + 7) // 8 * 8
    out = bytearray(at // 8 + (0 if l == PINS else (sum(bits(eng, w) for w in codes) + 7) // 8))
    for k, w in enumerate(ws):
        if w in codes:
            out[k >> 3] |= 1 << (k & 7)
            if l != PINS:
                at = put_bits(out, at, codes[w], bits(eng, w))
    return bytes(out)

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
    if w == W_UNI:
        return 2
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
    vals = {}
    got, at = get_list(b, HDR * 8, eng, ENDB)
    for w, c in got:
        lo, hi = rng(eng, w)
        if w == WV_LTE:
            for i, t in enumerate(TRIGS):
                if c >> i & 1:
                    vals[t] = EACH
                elif base and base.get(t) == EACH:
                    vals.setdefault(t, 0)
        else:
            vals[w] = val_of(w, lo, hi, c)
    marks, fm = [], None
    if b[0] & 1:
        got, at = get_list(b, at, eng, PINS)
        marks = [w for w, _ in got]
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
    head, tail = bytearray((0, amt)), b""
    for w in sorted(vals):
        if not wid_ok(w) or w in MBV_NEVER:
            raise ValueError("End B: wide id %d never differs between the ends" % w)
        if ref is not None and w in TRIGS and (vals[w] == EACH) != (ref[w] == EACH):
            pass
        elif ref is not None and code(eng, w, vals[w]) == code(eng, w, ref[w]):
            raise ValueError("End B: wide id %d equals the Original" % w)
    org = ref if ref is not None else base or {}
    stored = [w for w in sorted(vals) if w not in TRIGS or ref is None and w not in org or code(eng, w, vals[w]) != code(eng, w, org[w])]
    codes = {w: code(eng, w, vals[w]) for w in stored}
    each = lte(lambda t: vals.get(t, org.get(t)))
    if each != lte(org.get):
        codes[WV_LTE] = each
    out = put_list(eng, ENDB, codes)
    if marks:
        head[0] |= 1
        out += put_list(eng, PINS, {w: 1 for w in marks})
    if fm is not None:
        if eng != FM6_ENGINE or len(fm) != FM_N or any(not 0 <= v <= 99 for v in fm):
            raise ValueError("End B: the FM6 bytes are 65 values 0..99, FM6 only")
        head[0] |= 2
        tail, at = bytearray(FM_BYTES), 0
        for v in fm:
            at = put_bits(tail, at, v, 7)
    return bytes(head) + out + bytes(tail)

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
