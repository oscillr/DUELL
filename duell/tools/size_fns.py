#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
import re
import sys
from pathlib import Path

_ROOT = Path(__file__).resolve().parents[1]
SRC = _ROOT / "firmware" / "src" if (_ROOT / "firmware" / "src").is_dir() else _ROOT / "src"
SIZE_FILES = ["ui.c", "favorites.c", "menu_items.c", "icons.c", "ui_graph.c", "ui_draw.c", "ui_menu.c", "ui_input.c",
              "storage.c", "upreset.c", "project.c", "settings_persist.c",
              "editor.c", "editor_preferences.c", "editor_backup.c", "editor_menu.c", "console.c",
              "usb.c", "midi_uart.c", "midi_control.c", "midi_clock.c", "seq.c", "chord.c", "motion.c",
              "panel.c", "lcd.c", "gfx.c", "ota.c", "ota_hw.c", "up_fm6.c", "params.c", "editor_fm6.c",
              "ui_layer.c", "ui_perform.c", "ui_name.c", "ui_events.c", "main.c", "libc.c", "storage_hw.c", "engines.c",
              "editor_bypass.c", "editor_erase.c", "editor_learn.c", "editor_map.c", "editor_patchraw.c", "editor_wtab.c",
              "erase_data.c", "category.c", "ui_guide.c", "ui_speak.c", "multi.c",
              "ui_tools.c", "ui_kb.c", "ui_boxes.c", "ui_fm6op.c", "twin_graph.c",
              "editor_morph.c", "announce.c", "midi_learn.c", "patslot.c", "sounds.c",
              "usb_host.c", "fm6_vbank.c", "budget.c", "budget_feat.c", "morph.c",
              "ramplace.c", "unpack.h"]
ISR_ROOTS = ("fm1_alnk0_irq", "fm1_timer5_irq")
EVENT_FNS = {"events_block", "midi_event", "midi_note_event", "trk_note_on_now", "trk_note_on_1", "trk_note_off_1", "voice_start", "stk_start", "track_desc", "midi_map_cc", "midi_release", "midi_morph",
             "midi_glob_act", "midi_map_global", "input_on", "input_off", "strum_block", "cycle_start", "wave_note_on", "voice_trim_now", "trk_nvoice_eng"}
DEF = re.compile(r"^(?:static|void|int|uint\w*|int\w*|const)\b[^;=(]*?\b([A-Za-z_]\w*)\s*\(", re.M)
IR_DEF = re.compile(r"^(define [^\n]*?@\"?([\w.]+)\"?\([^\n]*\)(?: unnamed_addr| local_unnamed_addr)?)( #\d+[^\n]*\{)$",
                    re.M)

def definitions(text):
    names = []
    text = re.sub(r"/\*.*?\*/|//[^\n]*", " ", text, flags=re.S)
    for m in DEF.finditer(text):
        i, depth = m.end() - 1, 0
        while i < len(text):
            depth += {"(": 1, ")": -1}.get(text[i], 0)
            i += 1
            if depth == 0:
                break
        rest = re.sub(r"^(__attribute__\s*\(\(.*?\)\)\s*)+", "", text[i:i + 200].lstrip())
        if rest.startswith("{"):
            names.append(m.group(1))
    return names

def size_names():
    names = set()
    for f in SIZE_FILES:
        names.update(definitions((SRC / f).read_text()))
    return names

IR_BODY = re.compile(r"^define [^\n]*?@\"?([\w.]+)\"?\((.*?)^\}", re.M | re.S)
IR_REF = re.compile(r"@\"?([\w.]+)\"?")

def isr_reach(ir):
    body = {m.group(1): m.group(2) for m in IR_BODY.finditer(ir)}
    seen, todo = set(), [r for r in ISR_ROOTS if r in body]
    while todo:
        f = todo.pop()
        if f in seen:
            continue
        seen.add(f)
        todo += [g for g in IR_REF.findall(body[f]) if g in body and g not in seen]
    return seen

def main(src, dst):
    ir = Path(src).read_text()
    isr = isr_reach(ir)
    names, hit = (size_names() - isr) | EVENT_FNS, set()

    def mark(m):
        if m.group(2) not in names:
            return m.group(0)
        hit.add(m.group(2))
        return m.group(1) + " minsize" + m.group(3)
    Path(dst).write_text(IR_DEF.sub(mark, ir))
    print(f"size: {len(hit)} main-loop functions built for size ({len(names) - len(hit)} not in this build; "
          f"{len((size_names() & isr) - EVENT_FNS)} reached from an interrupt kept -Os)")
    return 0

if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:3]))
