#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DUELL_HOTRAM (bench builds R1..R3 only): which audio functions run from on-chip RAM, and how they get there."""
import struct
import sys

GROUPS = {
    1: ["uf_run", "uf_lps", "uf_lpm", "knee_top", "uf_voice", "fm6_op_run", "fm6_op_fb", "wave_render", "wv_lvl", "wv_warp"],
    2: ["eq_run", "ins_swept", "track_dist", "duck_run", "mix_spread", "track_insert",
        "rev_room", "rev_shim", "dly_mod_p", "cho_run_p", "cho_write_p", "dlyev_run_p", "dlyev_mix_p"],
    3: ["fm6_note_compute", "fm6_render", "fm6_carriers", "fm6_note_of", "wv_line", "sine_i", "osc_sine",
        "uf_coef", "uf_sh", "spread_clear", "mod_voice", "mod_voice_add", "morph_end", "perf_flanger", "perf_drive",
        "mod_busoff", "pn_open", "uf_line", "dly_top",
        "warm_side"],
}
WITHOUT = {
    4: ["eq_run"],
    5: ["eq_run", "ins_swept", "track_insert", "track_dist", "duck_run", "mix_spread"],
    6: ["rev_room", "rev_shim", "dly_mod_p", "cho_run_p", "cho_write_p", "dlyev_run_p", "dlyev_mix_p"],
}
WITHOUT[7] = []
WITHOUT[8] = GROUPS[1]
ONLY = {7: [1]}
PAD = {7: 12320}
OLD, NEW = b".text.", b".hotx."

NOT_HERE = []
SMK37_FLASH = ["cho_write_p", "dlyev_run_p", "dlyev_mix_p"]

def names(level):
    if level in ONLY:
        return [f for g in ONLY[level] for f in GROUPS[g]]
    top, skip = (3, WITHOUT[level]) if level in WITHOUT else (level, [])
    return [f for g in range(1, top + 1) for f in GROUPS[g] if f not in skip and f not in NOT_HERE]

def hot_place(obj, level):
    d = bytearray(obj)
    if d[:4] != b"\x7fELF" or d[4] != 1 or d[5] != 1:
        raise SystemExit("hot_fns: not a 32-bit little-endian ELF")
    shoff, = struct.unpack_from("<I", d, 32)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 46)
    sh = [struct.unpack_from("<IIIIIIIIII", d, shoff + i * shentsize) for i in range(shnum)]
    base = sh[shstrndx][4]

    def name(off):
        return bytes(d[base + off:d.index(b"\0", base + off)])
    by_name = {name(s[0]): s for s in sh}
    done, missing = [], []
    for f in names(level):
        s = by_name.get(OLD + f.encode())
        if s is None or s[1] != 1:
            missing.append(f)
            continue
        at = base + s[0]
        d[at:at + len(OLD)] = NEW
        done.append(f)
    left = {name(s[0]) for s in sh}
    if any(n.startswith(OLD) and n[len(OLD):].decode() in done for n in left):
        raise SystemExit("hot_fns: a renamed section kept its old name (a shared string?)")
    return bytes(d), done, missing

if __name__ == "__main__":
    if len(sys.argv) != 4:
        print(__doc__.strip().splitlines()[2])
        sys.exit(2)
    out, done, missing = hot_place(open(sys.argv[1], "rb").read(), int(sys.argv[3]))
    open(sys.argv[2], "wb").write(out)
    print(f"hot_fns: {len(done)} renamed .text.* -> .hotx.*; no section (inlined): {missing}")
