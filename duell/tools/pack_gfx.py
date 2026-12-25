# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca.
import re
from pathlib import Path

import gen_aa_font as gf

def nums(s):
    return [int(x, 0) for x in re.findall(r"0x[0-9a-fA-F]+|-?\d+", s)]

def carr(name, b, per=24):
    rows = [", ".join(map(str, b[i:i + per])) for i in range(0, len(b), per)]
    return f"static const uint8_t {name}[{len(b)}] = {{\n    " + ",\n    ".join(rows) + ",\n};"

def alpha(hc, d, off, n):
    if hc:
        return gf.huff_unpack(hc, d[off:] + [0, 0, 0], n)
    return [d[off + (i >> 1)] >> (0 if i & 1 else 4) & 15 for i in range(n)]

def encode(hc, v):
    if not hc:
        v = v + [0] * (len(v) & 1)
        return [v[i] << 4 | v[i + 1] for i in range(0, len(v), 2)]
    codes, code, k = {}, 0, gf.HC_MAXLEN
    for ln in range(gf.HC_MAXLEN):
        for _ in range(hc[ln]):
            codes[hc[k]] = (ln + 1, code)
            code, k = code + 1, k + 1
        code <<= 1
    best, cut = [0] * (len(v) + 1), [0] * len(v)
    for i in range(len(v) - 1, -1, -1):
        best[i] = 1 << 30
        for r in range(1, 17):
            if i + r > len(v) or v[i + r - 1] != v[i]:
                break
            c = codes.get((r - 1) << 4 | v[i])
            if c and c[0] + best[i + r] < best[i]:
                best[i], cut[i] = c[0] + best[i + r], r
    bits, i = "", 0
    while i < len(v):
        ln, c = codes[(cut[i] - 1) << 4 | v[i]]
        bits += format(c, f"0{ln}b")
        i += cut[i]
    bits += "0" * (-len(bits) % 8)
    return [int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)]

def hc_table(name, hc):
    lut, ln, code, k = [0] * 256, [], 0, 0
    for n in range(1, gf.HC_MAXLEN + 1):
        for _ in range(hc[n - 1]):
            if n <= 8:
                a = code << (8 - n)
                lut[a:a + (1 << (8 - n))] = [k + 1] * (1 << (8 - n))
            ln.append(n)
            code, k = code + 1, k + 1
        code <<= 1
    if k > 64 or k != len(hc) - gf.HC_MAXLEN or len(lut) != 256:
        raise SystemExit(f"pack_gfx: {name}: the code does not fit its table")
    return carr(name + "T", lut + ln + [0] * (64 - k) + hc) + f"\n#define {name} ({name}T + 320)"

def fonts(src):
    src = Path(src)
    t, before, after = src.read_text(), 0, 0
    for n in re.findall(r"static const aafont_t AF_(\w+) = ", t):
        f = [x.strip() for x in re.search(rf"aafont_t AF_{n} = \{{(.*?)\}};", t)[1].split(",")]
        np, m = 1 << int(f[-2]), re.search(rf"static const aag_t AF_{n}_G\[\d+\] = \{{(.*?)\n\}};", t, re.S)
        g = [tuple(nums(x)) for x in re.findall(r"\{([^}]*)\}", m[1])]
        dm = re.search(rf"static const uint8_t AF_{n}_DATA\[\d+\] = \{{(.*?)\}};", t, re.S)
        hm = re.search(rf"static const uint8_t AF_{n}_HC\[\d+\] = \{{(.*?)\}};", t, re.S)
        d, hc = nums(dm[1]), nums(hm[1]) if hm else []
        want = [(e, alpha(hc, d, e[0], e[4] * e[5])) for e in g]
        offs = sorted({e[0] for e in g if e[4] and e[5]})
        end = dict(zip(offs, offs[1:] + [len(d) - (2 if hc else 0)]))
        data, at, rows = [], {}, []
        for i in range(0, len(g), np):
            h = g[i:i + np]
            adv, ink = h[0][1], [e for e in h if e[4] and e[5]] or h[:1]
            by, lo = min(e[3] for e in ink), max(e[3] + e[5] for e in ink)
            if any(e[1] != adv for e in h):
                raise SystemExit(f"pack_gfx: {n}: a glyph's phases differ in their advance")
            r = adv | by << 10 | (lo - by) << 16
            rec = [r & 255, r >> 8 & 255, r >> 16]
            for e, v in want[i:i + np]:
                key = (e[0], e[2:])
                if key not in at:
                    b = [] if not (e[4] and e[5]) else d[e[0]:end[e[0]]] if (e[3], e[3] + e[5]) == (by, lo) else \
                        encode(hc, [0] * ((e[3] - by) * e[4]) + v + [0] * ((lo - e[3] - e[5]) * e[4]))
                    at[key] = len(data)
                    data += b
                p = at[key] | (e[2] + 2) << 14 | e[4] << 18
                if not (at[key] < 1 << 14 and 0 <= e[2] + 2 < 16 and e[4] < 64 and adv < 1024 and by < 64 and lo - by < 64):
                    raise SystemExit(f"pack_gfx: {n}: a glyph does not fit the fields")
                rec += [p & 255, p >> 8 & 255, p >> 16]
            rows += rec
        data += [0, 0] if hc else []
        for i, (e, v) in enumerate(want):
            q = rows[i // np * (3 + 3 * np):]
            r, p = q[0] | q[1] << 8 | q[2] << 16, (lambda a: a[0] | a[1] << 8 | a[2] << 16)(q[3 + 3 * (i % np):])
            by, bh, bw = r >> 10 & 63, r >> 16, p >> 18
            x = alpha(hc, data, p & 16383, bw * bh)
            pad = lambda y0, y1: [0] * ((y1 - y0) * bw)
            full = pad(by, e[3]) + v + pad(e[3] + e[5], by + bh) if e[4] and e[5] else []
            if (r & 1023, (p >> 14 & 15) - 2, bw) != (e[1], e[2], e[4]) or x != full:
                raise SystemExit(f"pack_gfx: {n}: entry {i} does not read back")
        one = lambda i: g[i][0] == g[i + 1][0]
        rd = lambda i: nums_off(rows, np, i)
        if np > 1 and any(one(i) != (rd(i) == rd(i + 1)) for i in range(0, len(g), np)):
            raise SystemExit(f"pack_gfx: {n}: a one-phase glyph changed")
        t = t.replace(m[0], carr(f"AF_{n}_G", rows)).replace(dm[0], carr(f"AF_{n}_DATA", data))
        t = t.replace(hm[0], hc_table(f"AF_{n}_HC", hc)) if hm else t
        before, after = before + 8 * len(g) + len(d), after + len(rows) + len(data)
    out = src.with_name(src.stem + "_p.h")
    out.write_text("/* made from " + src.name + " by tools/pack_gfx.py: the glyph tables packed, the same pixels */\n" + t)
    print(f"pack_gfx: fonts {before} -> {after} B")

def nums_off(rows, np, i):
    q = rows[i // np * (3 + 3 * np) + 3 + 3 * (i % np):]
    return (q[0] | q[1] << 8) & 16383

def keycaps(src):
    src = Path(src)
    t = src.read_text()
    h = int(re.search(r"#define KC_H (\d+)", t)[1])
    dm = re.search(r"static const uint8_t KC_DATA\[\d+\] = \{(.*?)\};", t, re.S)
    km = re.search(r"static const kc_t KC\[KC_COUNT\] = \{(.*?)\n\};", t, re.S)
    d, cols, ix, rows = nums(dm[1]), {}, [], []
    for off, w, label in re.findall(r"\{(\d+), (\d+), (\"[^\"]*\")\}", km[1]):
        v = alpha([], d, int(off), int(w) * h)
        rows.append(f"    {{{len(ix)}, {w}, {label}}},")
        ix += [cols.setdefault(tuple(v[x::int(w)]), len(cols)) for x in range(int(w))]
    if len(cols) > 256 or h != 13:
        raise SystemExit("pack_gfx: the keycaps have more than 256 different columns, or another height")
    col = [b for c in cols for b in encode([], list(c))]
    for (off, w, _), r in zip(re.findall(r"\{(\d+), (\d+), (\"[^\"]*\")\}", km[1]), rows):
        o, w = int(re.search(r"\d+", r)[0]), int(w)
        back = [col[ix[o + x] * 7 + (y >> 1)] >> (0 if y & 1 else 4) & 15 for y in range(h) for x in range(w)]
        if back != alpha([], d, int(off), w * h):
            raise SystemExit("pack_gfx: a keycap does not read back")
    t = t.replace(km[0], "static const kc_t KC[KC_COUNT] = {\n" + "\n".join(rows) + "\n};")
    t = t.replace(dm[0], carr("KC_IX", ix) + "\n" + carr("KC_COL", col))
    out = src.with_name(src.stem + "_p.h")
    out.write_text("/* made from " + src.name + " by tools/pack_gfx.py: the pills as columns, the same pixels */\n" + t)
    print(f"pack_gfx: keycaps {len(d)} -> {len(ix) + len(col)} B")
