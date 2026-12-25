# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca.
import lzma
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

ORDER = (".data", ".ram_text", ".ramx", ".ramz")
LC, LP, PB = 2, 1, 1
HEAD = 4 * len(ORDER)

def calls_abs(body, addr, back=False):
    w = list(struct.unpack(f"<{len(body) // 2}H", body))
    i = 0
    while i < len(w) - 1:
        if w[i] & 0xFFC0 == 0xEA80:
            i += 1
            a = (addr + 2 * (i - 1)) >> 1
            w[i] = (w[i] + (-a if back else a)) & 0xFFFF
        i += 1
    return struct.pack(f"<{len(w)}H", *w)

def up_sum(body):
    h = 2166136261
    for (w,) in struct.iter_unpack("<I", body):
        h = ((h ^ w) * 16777619) & 0xFFFFFFFF
    return h

def lzma_decode(s, total):
    p = [1024] * (1846 + (0x300 << (LC + LP)))
    out = bytearray()
    rng, code, at = 0xFFFFFFFF, int.from_bytes(s[:4], "big"), 4

    def bit(i):
        nonlocal rng, code, at
        if rng < 1 << 24:
            rng <<= 8
            code = code << 8 | (s[at] if at < len(s) else 0)
            at += 1
        b = (rng >> 11) * p[i]
        if code < b:
            rng = b
            p[i] += (2048 - p[i]) >> 5
            return 0
        rng -= b
        code -= b
        p[i] -= p[i] >> 5
        return 1

    def tree(i, n):
        m = 1
        for _ in range(n):
            m = m << 1 | bit(i + m)
        return m - (1 << n)

    def length(c, ps):
        if not bit(c):
            return tree(c + 2 + (ps << 3), 3)
        if not bit(c + 1):
            return 8 + tree(c + 130 + (ps << 3), 3)
        return 16 + tree(c + 258, 8)
    st, rep = 0, [0, 0, 0, 0]
    while len(out) < total:
        ps = len(out) & ((1 << PB) - 1)
        if not bit((st << 4) + ps):
            k = 1846 + 0x300 * (((len(out) & ((1 << LP) - 1)) << LC) + ((out[-1] if out else 0) >> (8 - LC)))
            m = 1
            if st >= 7:
                mb = out[-rep[0] - 1]
                while m < 0x100:
                    b = mb >> 7 & 1
                    mb = mb << 1 & 0xFF
                    y = bit(k + ((1 + b) << 8) + m)
                    m = m << 1 | y
                    if y != b:
                        break
            while m < 0x100:
                m = m << 1 | bit(k + m)
            out.append(m & 0xFF)
            st = 0 if st < 4 else st - 3 if st < 10 else st - 6
            continue
        if not bit(192 + st):
            n = length(818, ps)
            st = 7 if st < 7 else 10
            slot = tree(432 + (min(n, 3) << 6), 6)
            d = slot
            if slot >= 4:
                nb = (slot >> 1) - 1
                d = (2 | slot & 1) << nb
                k = 688 + d - slot - 1
                if slot >= 14:
                    x = 0
                    for _ in range(nb - 4):
                        if rng < 1 << 24:
                            rng <<= 8
                            code = code << 8 | (s[at] if at < len(s) else 0)
                            at += 1
                        rng >>= 1
                        x <<= 1
                        if code >= rng:
                            code -= rng
                            x |= 1
                    d += x << 4
                    nb, k = 4, 802
                m = 1
                for i in range(nb):
                    y = bit(k + m)
                    m = m << 1 | y
                    d += y << i
            rep = [d, *rep[:3]]
        else:
            if not bit(204 + st):
                if not bit(240 + (st << 4) + ps):
                    st = 9 if st < 7 else 11
                    out.append(out[-rep[0] - 1])
                    continue
            else:
                j = 1 if not bit(216 + st) else 2 if not bit(228 + st) else 3
                rep.insert(0, rep.pop(j))
            n = length(1332, ps)
            st = 8 if st < 7 else 11
        for _ in range(n + 2):
            out.append(out[-rep[0] - 1])
    return bytes(out), at

def pack(secs):
    for a, b in secs:
        if len(b) % 4 or a % 4:
            raise SystemExit(f"rampack: a section at {a:#x} of {len(b)} B is not whole words")
    flat = b"".join(calls_abs(b, a) for a, b in secs)
    s = lzma.compress(flat, format=lzma.FORMAT_RAW, filters=[dict(
        id=lzma.FILTER_LZMA1, preset=9 | lzma.PRESET_EXTREME, lc=LC, lp=LP, pb=PB, nice_len=273, dict_size=1 << 20)])
    if s[0]:
        raise SystemExit("rampack: the stream does not start with 0")
    used = lzma_decode(s[1:], len(flat))[1]
    blob = struct.pack(f"<{len(secs)}I", *(up_sum(b) for _, b in secs)) + s[1:1 + used]
    blob += b"\xff" * (-len(blob) % 4)
    if unpack(blob, [(a, len(b)) for a, b in secs]) != [b for _, b in secs]:
        raise SystemExit("rampack: the packed image does not give the sections back")
    return blob

def unpack(blob, where):
    flat = lzma_decode(blob[HEAD:], sum(n for _, n in where))[0]
    out, i = [], 0
    for a, n in where:
        out.append(calls_abs(flat[i:i + n], a, back=True))
        i += n
    return out

def c_check(blob, secs, header, test):
    cc = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
    if not cc:
        return None
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        (d / "blob").write_bytes(blob)
        (d / "want").write_bytes(struct.pack("<I", len(secs)) + b"".join(struct.pack("<II", a, len(b)) for a, b in secs) + b"".join(b for _, b in secs))
        r = subprocess.run([cc, "-O1", "-std=gnu99", "-Wall", "-I", str(Path(header).parent), str(test), "-o", str(d / "t")], capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(f"rampack: {Path(test).name} does not compile:\n{r.stderr}")
        r = subprocess.run([str(d / "t"), str(d / "blob"), str(d / "want")], capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(f"rampack: unpack.h on the computer: {r.stdout}{r.stderr}")
        return r.stdout.strip()
