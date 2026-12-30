# SPDX-License-Identifier: GPL-3.0-only
import os

ENGINES = {
    "PHYS": ["phys_render", "px_string_block", "px_string_run", "px_memb_block", "px_modal_block", "px_modal_run",
             "px_string_excite", "px_symp_run", "px_symp_block", "px_modal_exciter", "px_exp2", "px_svf_coef",
             "phys_symp_pitches", "px_sin", "px_modal_q", "px_isqrt64"],
    "ANALOG": ["analog_render", "an_pass", "an_wave", "an_run", "an_edges", "an_steps", "mx_line"],
    "PHASE": ["phase_render", "phase_render_0", "pd_line", "pd_setup", "pd_wave", "pd_sl", "pd_pair", "pd_gap", "pd_seam", "pd_glide"],
    "LOFI": ["lofi_render", "lofi_amp", "lofi_lvl"],
    "VOICE": ["formant_render", "fres_coef", "vowel_at", "fmt_ratio"],
    "NOISE": ["noise_render", "noise_inc"],
}
NAMES = [f for fs in ENGINES.values() for f in fs]
C1_NAMES = ["fm1_c1_main"]
X_FROM_Z = ["mod_tsrc", "mod_part_put", "ins_lofi", "ins_drive", "chain_noise", "noi_k", "chain_f2", "chain_sub"]
if os.environ.get("DUELL_TWOCORE") == "1":
    NAMES = NAMES + ["f2_go", "f2_svf", "f2_comp", "f2_drv", "sub_pass", "f2_guard", "f2_lad", "uf_any", "uf_lim"] + X_FROM_Z
    NAMES = [f for f in NAMES if f not in ("px_sin", "px_modal_q", "px_isqrt64", "noise_inc", "fmt_ratio")]
ELF_NAMES = NAMES + (C1_NAMES if os.environ.get("DUELL_TWOCORE") == "1" else [])
LO, HI = 0x01C00000, 0x01C07F00
