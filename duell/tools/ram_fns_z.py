# SPDX-License-Identifier: GPL-3.0-only
import os

GROUPS = {
    "FM6": ["fm6_sync", "fm6_block", "morph_fm6", "fm6_done", "fm6_env_advance", "morph_fm_v", "atg_fm6",
            "fm6_penv_advance", "fm_byte", "morph_stale"],
    "WAVE": ["wv_speed", "wave_block", "wv_dmix"],
    "WHEEL": ["wheel_render", "wheel_block", "drw_tilt", "drw_level"],
    "VOICE LOOP": ["part_voice", "lfo_tick", "uf_edge", "esync_one", "atg_voice", "lfo_wave_of", "esync_coefs", "atgt_bits",
                   "lfo_sync_inc", "esync_coef", "esync2_coef", "spread_sum"],
    "MOD": ["mod_begin", "mod_tsrc", "mod_depth", "mod_part_put", "mod_gain", "mod_end"],
    "MORPH": ["morph_apply", "morph_begin", "morph_dip"],
    "HELPERS": ["__udivdi3", "memcpy", "div_divlu", "memset", "div_samples", "beat_samples", "part_rand", "div_nlz32",
                "phys_slot_of", "phys_reset"],
}
NAMES = [f for fs in GROUPS.values() for f in fs]
TWOCORE_GROUPS = {
    "PART CHAIN": ["part_fx", "part_mix", "part_rest", "pfx_mix", "pfx_mute", "pfx_snap", "pfx_restart", "acc_prep", "part_lvl", "lvl_follow", "pan_follow", "dist_follow",
                   "space_tap", "duck_part", "perf_mute", "perf_mute_sd", "perf_mute_rest",
                   "dist_run", "mx_slew"],
    "EQ AND INSERTS": ["track_eq", "eq_design", "eq_taylor", "eq_q28", "eq_hz_q8", "eq_rest", "ins_lofi", "ins_drive", "ins_isqrt", "ins_rest", "__divdi3"],
    "CORE 1": ["tc_c1_init", "retired_render", "vs_render_set_c1", "vs_render_set_pn", "voice_render", "voice_render_own", "pn_write"],
    "VOICE CHAIN (job B)": ["chain_block", "chain_f1", "chain_stages", "chain_raw", "stk_render", "mod_pd", "track_desc", "xdesc"],
    "TWIN, SUB, CYCLE, STEPS (jobs E, F)": ["chain_f2", "chain_f2_pre", "chain_f2_on", "f2_plan", "f2_cut", "mod_f2_voice",
                   "chain_sub", "chain_sub_on", "layer_gain", "fm6_sub_follow", "cycle_tick", "cycle_value", "wave_steps", "chain_voice"],
    "VOICE SPLIT (2026-11-05)": ["part_stages", "tc_blk_hash", "tc_set_run", "vs_merge", "voice_step", "f2_bypmix", "f2_bypsave",
                   "plain_fx", "spread_fx", "spread_duck", "fxb_pre", "fxb_sends", "fxb_mix", "fxb_done", "fxb_save"],
    "TWO-PHASE JOB (2026-11-07)": ["tc_ctx_hash", "mix_globals", "dly_glide"],
    "NOTE PATH (2026-11-08)": ["midi_in_take", "midi_event", "midi_note_event", "input_on", "lay_input", "midi_note_held", "midi_local_held", "midi_track",
                   "trk_note_on_1", "trk_note_on_now", "voice_start", "cycle_start", "voice_trim_now", "trk_nvoice_eng", "voice_pool_room", "trk_nvoice",
                   "vp_now", "vp_sounding", "voice_oldest", "trk_note_off_1", "vs_block", "wave_note_on",
                   "stk_start", "stk_ceil", "uni_of"],
    "EVENT STEP (2026-11-10)": ["events_block", "strum_block", "sense_gate", "velo_at_block", "duck_pump", "mod_midi",
                   "midi_map_cc", "map_line", "midi_cc_set", "param_desc_of", "midi_morph", "morph_push", "midi_glob_act",
                   "midi_map_global", "midi_in_block", "mo_flush", "midi_out_event", "midi_expression_channel", "midi_release", "input_off"],
    "BUTTON SCAN (2026-11-10)": ["fm1_input_tick", "fm1__keys_frame", "fm1__sr_bits", "sense_update", "sense_want_drive", "sk_driven", "sk_finish", "sk_range",
                   "sk_land", "sk_publish", "sk_final_depth", "sc_pow12", "sc_log2q8", "sc_ev_push"],
}
VOICE_SPLIT_OUT = ("fm6_sync", "morph_stale", "fm_byte")
TWOCORE = os.environ.get("DUELL_TWOCORE") == "1"
if TWOCORE:
    NAMES = NAMES + [f for fs in TWOCORE_GROUPS.values() for f in fs]
    NAMES = [f for f in NAMES if f not in ("mod_tsrc", "mod_part_put", "ins_lofi", "ins_drive", "part_voice", "chain_f2", "chain_sub") + VOICE_SPLIT_OUT]
NAMES = NAMES + ["fl_erase4k_led", "fl_led_col"]
NAMES = NAMES + ["wv_blep"]
if TWOCORE:
    NAMES = NAMES + ["noise_inc", "fmt_ratio"]
NAMES = NAMES + ["track_dist_lr", "spread_join", "lofi_go", "phase_go", "phase_far_go"]
if TWOCORE:
    NAMES = [f for f in NAMES if f not in ("eq_design", "eq_taylor", "eq_q28", "eq_hz_q8", "__divdi3", "morph_apply", "morph_fm_v", "space_tap")] + ["px_string_go", "px_symp_go", "px_modal_key", "px_modal_end", "formant_gain",
        "px_sin", "px_modal_q", "px_isqrt64"]
NAMES = [f for f in NAMES if f not in ("stk_start", "wave_note_on")]
NAMES = [f for f in NAMES if f not in ("part_rest", "xdesc", "param_desc_of", "__udivdi3", "div_divlu", "div_nlz32")] + ["mr_get", "dep_follow", "knob_open", "pn_src", "vs_open", "eng_mem_claim", "sense_at_value", "acc_sum", "mix_events_pre",
    "pn_env", "lfn_run", "note_src", "pn_in", "pn_res_part", "drift_voice", "uf_wgts", "master_dac", "mod_space_off", "knob_close",
    "lfn_start", "lfn_part", "glide_set", "voice_kill", "trk_unison", "vs_use", "mod_cycle_voice"]
if TWOCORE:
    NAMES += [f for f in ("uf_stage_w", "uf_damp", "res_k", "uf_body", "uf_go", "fm_byte", "morph_fm_v", "mod_busoff", "pn_own", "pn_open", "pn_dest", "pn_depth", "fm6_gl", "space_tap", "tcr_stage2",
        "morph_stale", "arp_mode") if f not in NAMES]
if TWOCORE:
    NAMES = [f for f in NAMES if f not in ("cycle_start", "lfn_start", "lfn_part", "glide_set", "morph_fm_v", "pfx_restart", "voice_oldest")] + ["mod_rare", "pn_add", "xdesc"]
if TWOCORE:
    NAMES = [f for f in NAMES if f not in ("mod_busoff", "pn_open", "voice_kill")]
if TWOCORE:
    NAMES += ["f2_comb"]
HI = 0x01C74000
