#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Rasterise the Fukiai icon font (web/fukiai.ttf, MIT, (c) Hügelton Instruments) into"""
import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import aa_raster as ar
from gen_aa_font import huff_pack, huff_unpack

ROOT = Path(__file__).resolve().parents[1]

LEGACY = {
    "generic": "ui_knob", "attack": "function_env_adsr_attack", "decay": "function_env_adsr_decay",
    "sustain": "function_env_adsr_sustain", "release": "function_env_adsr_release", "env": "function_env_adsr_lin",
    "cutoff": "function_filter_lpf", "reso": "function_filter_lpf_peak", "rate": "symbol_speed",
    "lfo_wave": "waveform_sine", "wave": "waveform_variant", "pulse": "waveform_pulse_quarter",
    "shape": "waveform_variant_four", "pitch": "waveform_pitch", "tune": "symbol_tuning",
    "detune": "function_phaseout", "transpose": "control_arrow_up_down", "octave": "control_arrow_up",
    "level": "symbol_volume", "pan": "symbol_pan", "mute": "control_speaker_mute",
    "dist": "function_signal_clip", "drive": "symbol_diode", "fold": "waveform_fold", "bits": "function_mask",
    "chorus": "symbol_waves", "delay": "symbol_echo", "reverb": "symbol_spring", "feedback": "symbol_feedback",
    "arp": "control_arrow_loop", "gate": "function_gate_unipolar", "swing": "symbol_swing",
    "tempo": "symbol_tempo", "scale": "control_arow_scale", "quantize": "symbol_grid",
    "glide": "symbol_transition", "slide": "symbol_rise", "voice": "symbol_primitives_o", "mod": "symbol_modular",
    "noise": "waveform_noise_white", "sub": "symbol_bass", "ratio": "function_multiply",
    "algorithm": "symbol_node", "steps": "symbol_grid_nine", "accent": "symbol_thunder_f",
    "time": "symbol_clock", "phase": "function_phase", "fade": "waveform_fade", "mix": "symbol_combine",
    "keytrack": "symbol_keyboard", "size": "control_arrow_both", "damp": "symbol_weight",
    "tone": "function_filter_band", "sweep": "symbol_warp", "vibrato": "waveform_cos",
    "hold": "symbol_lock_close_f", "order": "symbol_sort", "prob": "symbol_dice",
    "length": "control_arrow_end", "division": "note_quarter", "chip": "symbol_primitives_f",
    "midi": "port_midi", "save": "symbol_download_as", "load": "symbol_folder_open", "clear": "symbol_trash",
    "w_sin": "waveform_sine", "w_tri": "waveform_triangle_ac", "w_saw": "waveform_sawtooth_ac",
    "w_sqr": "waveform_square", "w_pls": "waveform_pulse_quarter", "w_pwm": "waveform_pulse_half",
    "w_sh": "waveform_noise_step", "w_dsin": "function_signal_double", "w_spls": "waveform_pulse_eighth",
    "w_rsaw": "waveform_sawtooth_ac_inv", "w_rtri": "waveform_triangle_dc", "w_rtrp": "waveform_triangle_dc_inv",
    "mouth": "symbol_mouth", "trio": "symbol_primitives_o",
    "drawbar": ("symbol_drawbar", "ui_slider_vertical"), "grain": "symbol_cloud_o", "phys": "symbol_pick",
}

EXTRA = {
    "x_play": "control_play_f", "x_stop": "control_stop_f", "x_rec": "control_rec_f", "x_rec_o": "control_rec_o",
    "x_usb": "port_usb_c", "x_star": "symbol_star", "x_cog": "symbol_cog", "x_lock": "symbol_lock_close_f",
    "x_folder": "symbol_folder", "x_warn": "symbol_error", "x_speaker": "control_speaker_2", "x_info": "symbol_info_f",
    "x_left": "symbol_carret_left", "x_right": "symbol_carret_right",
    "x_mixer": "ui_slider_vertical", "x_pattern": "symbol_grid_nine", "x_song": "symbol_disc",
    "x_motion": "symbol_motion", "x_motion_rec": "symbol_motion_rec", "x_motion_del": "symbol_motion_delete",
    "x_doctor": "symbol_doctor", "x_bat0": "system_battery_0", "x_bat1": "system_battery_1",
    "x_bat3": "system_battery_3", "x_bat4": "system_battery_4", "x_bat_chg": "system_battery_charging",
    "x_knob": "ui_knob", "x_hpf": "function_filter_hpf",
    "x_repeat": "control_arrow_loop", "x_reverse": "control_reverse_f", "x_tstop": "symbol_stop",
    "x_freeze": "symbol_freeze",
    "x_oct_up": ("symbol_pitch_up", "control_arrow_up"), "x_oct_dn": ("symbol_pitch_down", "control_arrow_down"),
    "x_nofile": "symbol_document_disabled",
    "x_eye": "symbol_eye",
}

FIT_TO = {"system_battery_0": "system_battery_4"}

SMALL_EXTRA = ["x_star", "x_lock", "x_cog", "x_usb", "x_warn", "x_folder", "x_left", "x_right",
               "x_mixer", "x_pattern", "x_song", "x_motion", "x_motion_rec", "x_motion_del",
               "x_hpf", "x_repeat", "x_reverse", "x_tstop", "x_freeze"]
NOT_DRAWN = []

HUGE_DEFAULT = ["x_bat0", "x_bat1", "x_bat3", "x_bat4", "x_bat_chg", "x_usb"]

BIG_DEFAULT = ["x_play", "x_stop", "x_rec", "x_rec_o", "x_usb", "x_star",
               "x_cog", "x_warn", "x_speaker", "x_info", "x_eye", "midi",
               "wave", "algorithm", "phase", "bits", "mouth", "trio", "drawbar", "grain",
               "phys", "noise", "mod", "tempo",
               "x_song", "x_motion", "x_motion_del", "x_doctor", "x_knob", "rate", "x_bat0", "x_bat1", "x_bat3", "x_bat4", "x_bat_chg",
               "x_nofile"]

def glyph_table(font_path):
    from fontTools.ttLib import TTFont
    f = TTFont(str(font_path))
    return {name: cp for cp, name in f.getBestCmap().items()}

def resolve(glyph, cps):
    if isinstance(glyph, tuple):
        return next((g for g in glyph if g in cps), glyph[-1])
    return glyph

def fitted_font(font_path, out_dir, names):
    from fontTools.pens.recordingPen import RecordingPen
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    from fontTools.ttLib import TTFont
    f = TTFont(str(font_path), recalcBBoxes=False)
    flags = f["head"].flags
    upm, glyf, hmtx, gs = f["head"].unitsPerEm, f["glyf"], f["hmtx"], f.getGlyphSet()
    fixed = []

    def area(pts):
        return sum(pts[i][0] * pts[i - 1][1] - pts[i - 1][0] * pts[i][1] for i in range(len(pts))) / 2

    for g, ref in FIT_TO.items():
        if g not in names or g not in glyf.glyphs or hmtx[g][0] == upm:
            continue
        rec = RecordingPen()
        gs[g].draw(rec)
        contours, cur = [], []
        for op, args in rec.value:
            cur.append((op, args))
            if op in ("closePath", "endPath"):
                contours.append(cur)
                cur = []
        info = []
        for c in contours:
            pts = [p for _, args in c for p in args]
            xs, ys = [p[0] for p in pts], [p[1] for p in pts]
            info.append((area(pts), (min(xs), min(ys), max(xs), max(ys))))
        outer = max(range(len(info)), key=lambda i: abs(info[i][0]))
        sign = info[outer][0] > 0

        def near(p, q):
            return all(abs(u - v) <= 2 for u, v in zip(p, q))
        keep = [c for i, c in enumerate(contours)
                if not ((info[i][0] > 0) == sign and i != outer and
                        any(j != i and (info[j][0] > 0) != sign and near(info[i][1], info[j][1]) for j in range(len(info))))]
        x0 = min(info[i][1][0] for i in range(len(info)))
        y0 = min(info[i][1][1] for i in range(len(info)))
        x1 = max(info[i][1][2] for i in range(len(info)))
        y1 = max(info[i][1][3] for i in range(len(info)))
        r = glyf[ref]
        stored = (r.xMin, r.yMin, r.xMax, r.yMax)
        r.recalcBounds(glyf)
        sx, sy = (r.xMax - r.xMin) / (x1 - x0), (r.yMax - r.yMin) / (y1 - y0)
        pen = TTGlyphPen(None)
        for c in keep:
            for op, args in c:
                getattr(pen, op)(*[(r.xMin + (x - x0) * sx, r.yMin + (y - y0) * sy) for x, y in args])
        r.xMin, r.yMin, r.xMax, r.yMax = stored
        new = pen.glyph()
        new.xMin, new.yMin, new.xMax, new.yMax = stored
        glyf[g] = new
        hmtx[g] = hmtx[ref]
        fixed.append((g, len(contours) - len(keep)))
    if not fixed:
        return str(font_path), fixed
    p = Path(out_dir) / (Path(font_path).stem + "_fitted.ttf")
    f["head"].flags = flags
    f.save(str(p))
    return str(p), fixed

def ink_box(b, s):
    xs, ys = [], []
    for i in range(s * s):
        if (b[i >> 1] >> (0 if i & 1 else 4)) & 15:
            xs.append(i % s)
            ys.append(i // s)
    return min(xs), min(ys), max(xs) + 1, max(ys) + 1

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?")
    ap.add_argument("--font", default=str(ROOT / "web" / "fukiai.ttf"))
    ap.add_argument("--json", default=str(ROOT / "assets" / "icons.json"), help="legacy icon names (order = enum)")
    ap.add_argument("--sizes", default="12,16,24")
    ap.add_argument("--big", default=",".join(BIG_DEFAULT))
    ap.add_argument("--gamma", type=float, default=1.0)
    ap.add_argument("--prefix", default="ICON_", help="enum prefix (the preview uses XI_ next to the firmware's ICON_)")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--report", action="store_true")
    a = ap.parse_args()
    cps = glyph_table(a.font)
    if a.list:
        for name, cp in sorted(cps.items(), key=lambda kv: kv[1]):
            print(f"U+{cp:04X} {name}")
        return
    if not a.out:
        ap.error("OUT.h is required")
    legacy = json.loads(Path(a.json).read_text())["names"]
    names = list(legacy) + list(EXTRA)
    glyph_of = {n: resolve(g, cps) for n, g in {**LEGACY, **EXTRA}.items()}
    missing = [n for n in legacy if n not in LEGACY]
    bad = [f"{n} -> {g}" for n, g in glyph_of.items() if g not in cps]
    if missing or bad:
        print("unmapped legacy names:", missing, "\nglyphs not in the font:", bad)
        raise SystemExit(1)
    font, fixed = fitted_font(a.font, Path(a.out).parent, set(glyph_of.values()))
    for g, dropped in fixed:
        print(f"icons: {g} is off the em in {Path(a.font).name}: fitted to {FIT_TO[g]}'s box"
              + (f", {dropped} filled counter copy dropped" if dropped else ""))
    for n, g in {**LEGACY, **EXTRA}.items():
        if isinstance(g, tuple) and glyph_of[n] != g[0]:
            print(f"icons: {n}: {g[0]} not in the font yet, using {glyph_of[n]}")
    mended = {g for g, _ in fixed}
    sizes = [int(s) for s in a.sizes.split(",")]
    big = [b for b in a.big.split(",") if b]
    out = [f"/* generated by tools/gen_aa_icons.py from {Path(a.font).name} (Fukiai, MIT, (c) 2026 Hügelton Instruments) */",
           "#pragma once", "#include <stdint.h>", "enum {"]
    out += [f"    {a.prefix}{n.upper()}," for n in names]
    out += [f"    {a.prefix}COUNT", "};", ""]
    cells = {}
    for s in sizes:
        subset = ([n for n in names if (n in legacy and n not in NOT_DRAWN) or n in SMALL_EXTRA] if s == min(sizes) else
                  [n for n in names if n in HUGE_DEFAULT] if s == 24 else [n for n in names if n in big])
        cells[s] = []
        for n in subset:
            b, ink = ar.raster_icon(font if glyph_of[n] in mended else a.font, s, cps[glyph_of[n]], a.gamma)
            assert ink, f"{n} is empty at {s}px"
            cells[s].append((n, [v for i in range(s * s) for v in (b[i >> 1] >> (0 if i & 1 else 4) & 15,)], b))
    hc, packed = huff_pack([v for s in sizes for _, v, _ in cells[s]])
    packed = iter(packed)
    out.append("/* the cells' Huffman code (gen_aa_font.py huff_pack; gfx.c cv_alpha_hc) */")
    import pack_gfx
    out.append(pack_gfx.hc_table("AI_HC", hc))
    cost = {}
    for s in sizes:
        data, offs, idx, inks = bytearray(), [], [0xFF] * len(names), []
        for n, v, b in cells[s]:
            p = next(packed)
            assert huff_unpack(hc, p, s * s) == v
            idx[names.index(n)] = len(offs)
            offs.append(len(data))
            data += p
            inks.append(ink_box(b, s))
        data += bytes(2)
        assert len(data) < 65536
        out.append(f"#define AI{s}_N {len(offs)}")
        out.append(ar.c_array(f"AI{s}_DATA", "uint8_t", list(data), 24, "0x{:02x}"))
        out.append(ar.c_array(f"AI{s}_OFF", "uint16_t", offs, 16))
        out.append(ar.c_array(f"AI{s}_IDX", "uint8_t", idx, 24))
        if s <= 16:
            out.append(f"/* the cells' ink boxes: x0 | y0 << 4 | (x1 - 1) << 8 | (y1 - 1) << 12 */")
            out.append(ar.c_array(f"AI{s}_INK", "uint16_t",
                                  [x0 | y0 << 4 | (x1 - 1) << 8 | (y1 - 1) << 12 for x0, y0, x1, y1 in inks], 12))
            ib = 2 * len(inks)
        else:
            out.append(f"/* the cells' ink boxes: x0 | y0 << 8 | x1 << 16 | y1 << 24 */")
            out.append(ar.c_array(f"AI{s}_INK", "uint32_t",
                                  [x0 | y0 << 8 | x1 << 16 | y1 << 24 for x0, y0, x1, y1 in inks], 8))
            ib = 4 * len(inks)
        out.append("")
        cost[s] = (len(offs), len(data) + 2 * len(offs) + len(idx) + ib)
    cost[0] = (0, 320 + len(hc))
    Path(a.out).write_text("\n".join(out))
    tot = sum(c[1] for c in cost.values())
    for s, (n, b) in cost.items():
        print(f"icons {s}px: {n} cells, {b} B" if s else f"icons code: {b} B")
    print(f"icons total {tot} B -> {a.out}   ({len(legacy)} legacy names + {len(EXTRA)} new)")
    if a.report:
        for n in names:
            print(f"  {a.prefix}{n.upper():12s} {glyph_of[n]}")

if __name__ == "__main__":
    main()
