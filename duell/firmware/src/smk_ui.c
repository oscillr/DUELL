/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */

static uint8_t smk_nr_held, smk_nr_used, smk_nr_done;
static int32_t smk_preset_acc;

static int smk_part_page(void)
{
    return !ui.menu && (smk_stack_page(cur_page()) || (!page_global(cur_page()) && cur_page()->scope != SC_MODE));
}

static int smk_octdn_only(void)
{
    return ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) && !((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u);
}
static void smk_perf_turn(uint32_t k, int32_t s)
{
    uint32_t part, id, kind = smk_pf_get(k, &part, &id), role = EN_K1 + (k & 3u);
    int reset = smk_octdn_only();
    if (reset)
        oct_mod = 1;
    if (kind == SPK_MACRO) {
        if (id == MAC_MORPH)
            morph_act(MQ_FADER, 1u << part, reset ? 0u : (uint32_t)clamp((int32_t)morph_fader_of(part) + accel(role, s, 127), 0, 127), part);
        else if (id == MAC_SPACE) {
            if (reset)
                perf_space = 0;
            else
                space_turn(role, s);
        } else if (id == MAC_KILL) {
            perf_fading = 0;
            perf_filt = (int8_t)(reset ? 0 : clamp(perf_filt + accel(role, s, 200), -100, 100));
        } else if (id >= MAC_TIMBRE && id <= MAC_MOTION)
            mac_part_put(id, 1u << part, reset ? 0 : mac_v[part % NLIVE][id - MAC_TIMBRE] + accel(role, s, 200));
        return;
    }
    if (kind == SPK_GLOBAL) {
        const param_desc_t *d;
        int16_t *vp;
        if (id == SG_VOL) {
            smk_volume_put(reset ? SMK_VOL_DEF : (uint32_t)clamp((int32_t)smk_volume() + accel(role, s, 100), 0, 100));
            return;
        }
        if (SG_SPECIAL(id) || !(d = glob_desc(id)))
            return;
        vp = smk_gvp(id);
        if (card_hidden_vp(vp))
            return;
        *vp = (int16_t)(reset ? d->def : param_turn(d, *vp, accel(role, s, d->fmt == F_ENUM ? 0 : d->max - d->min)));
        if (vp == &song.g[G_DMDEP])
            dmd_auto = 0;
        return;
    }
    if (kind == SPK_TRACK) {
        track_t *t = &trk[part];
        const param_desc_t *d = track_desc(t, id);
        int32_t v;
        if (!d || d->max == d->min)
            return;
        v = reset ? d->def : param_turn(d, t->p[id], accel(role, s, d->fmt == F_ENUM ? 0 : d->max - d->min));
        if (id == P_TWTYPE)
            twin_type_set(t, v == TT_COMB && (t->eng_req == ENGI_WAVE || t->eng_req == ENGI_PHYS) ? TT_LADDER : v);
        else if (id == XW_BASE + X_LINK)
            twin_link_set(t, v);
        else
            t->p[id] = (int16_t)v;
        chords_wake(id, v);
        if (id == P_DKSRC)
            duck_set_part(part);
        motion_capture(t, id, t->p[id]);
    }
}
static void smk_assign(uint32_t k)
{
    uint32_t part, id, kind;
    char nm[24], kn[12];
    smk_nr_used = 1;
    if ((smk_nr_done >> k) & 1u)
        return;
    smk_nr_done |= (uint8_t)(1u << k);
    kind = smk_target(k, &part, &id);
    if (kind == SPK_NONE) {
        ui_message("NOTHING TO ASSIGN");
        return;
    }
    smk_pf_put(k, kind, part, id);
    smk_pf_name(k, nm);
    str_cpy(kn, "KNOB ", sizeof kn);
    fmt_int(kn + 5, (int32_t)k + 1);
    str_cpy(kn + str_len(kn), ": ", sizeof kn - str_len(kn));
    ui_say(kn, nm);
}
static void smk_g1_half(uint32_t k, int32_t s)
{
    static page_t half;
    const page_t *pg = cur_page();
    uint32_t i;
    half = *pg;
    for (i = 0; i < 4u; i++)
        half.id[i] = pg->id2[i];
    half.graph = GR_NONE;
    half.g8 = SMK_G8_HALF;
    smk_pg_over = &half;
    if (smk_octdn_only()) {
        (void)knob_reset(k);
        oct_mod = 1;
    } else {
        edit_param(k, s);
    }
    smk_pg_over = 0;
}

static int32_t smk_knob(uint32_t k)
{
    int32_t a = fm1_enc_take(k), b = fm1_enc_take(k + 4u);
    if (!a && !b)
        return 0;
    if (ui.guide)
        return a + b;
    if (smk_ov_shown) {
        if (smk_ov_shown == 4u)
            smk_pad_block = 1;
        else {
            smk_ov_block = 1;
            smk_ov_ms = fm1_ms;
        }
        smk_ov = 0;
        return 0;
    }
    if ((fm1_in.buttons >> panel.btn[B_HOME]) & 1u) {
        ui.home_t0 |= 2u;
        if (smk_part_page() || ui.perf)
            track_select(b && !a ? 1u : a && !b ? 0u : song.sel);
        smk_preset_acc += a + b;
        return 0;
    }
    if (!ui.perf && !ui.menu && cur_page()->scope == SC_MORPH && cur_page()->graph != GR_MORPHSET && k == 0u) {
        track_select(b && !a ? 1u : a && !b ? 0u : song.sel);
        smk_preset_acc += a + b;
        return 0;
    }
    if (smk_nr_held && ((fm1_in.buttons >> SMK_B_NOTE_REPEAT) & 1u)) {
        if (!ui.perf && !ui.menu) {
            if (a)
                smk_assign(k);
            if (b)
                smk_assign(k + 4u);
        }
        return 0;
    }
    if (ui.perf && !ui.menu && !layer_held()) {
        if (a)
            smk_perf_turn(k, a);
        if (b)
            smk_perf_turn(k + 4u, b);
        return 0;
    }
    if (!ui.menu && !layer_held() && cur_page()->g8) {
        if (b)
            smk_g1_half(k, b);
        return a;
    }
    if (!ui.menu && !layer_held() && cur_page()->fam == FAM_GLO && cur_page()->id[0] == P_LEVEL && (k == 0u || k == 2u)) {
        if (k == 2u && a + b) {
            int reset = smk_octdn_only();
            if (reset)
                oct_mod = 1;
            smk_volume_put(reset ? SMK_VOL_DEF : (uint32_t)clamp((int32_t)smk_volume() + accel(EN_K3, a + b, 100), 0, 100));
        }
        return 0;
    }
    if (!smk_part_page() || cur_page()->graph == GR_MOD)
        return a + b;
    if (b && k == 2u && cur_page()->graph == GR_TOOLS && smk_stack_page(cur_page()))
        b = 0;
    if (!a && !b)
        return 0;
    if (a)
        smk_turn_mark(0u, k);
    if (b)
        smk_turn_mark(1u, k);
    if (b && !a) {
        track_select(1u);
        return b;
    }
    if (a && !b) {
        track_select(0u);
        return a;
    }
    return song.sel ? b : a;
}

static int32_t smk_preset_take(void)
{
    int32_t s = smk_preset_acc;
    smk_preset_acc = 0;
    return s;
}

static void smk_chord_page(void)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == GR_CHORD)
            break;
    if (i >= NPAGES)
        return;
    if (ui.perf)
        perf_off();
    ui.page = (uint8_t)i;
    ui.fam_last[PAGES[i].fam] = ui.page;
    page_entered();
}

static void smk_bank_tap(uint32_t fam)
{
    uint32_t p;
    if (ui.perf)
        perf_off();
    if (cur_page()->fam == fam && cur_page()->graph != GR_MOD) {
        open_family(fam);
        return;
    }
    p = ui.fam_last[fam];
    if (PAGES[p].fam != fam || PAGES[p].graph == GR_MOD)
        p = page_first(fam);
    ui.page = (uint8_t)p;
    ui.fam_last[fam] = ui.page;
    page_entered();
}
static void smk_matrix(void)
{
    uint32_t i;
    if (!ui.perf && !ui.menu && cur_page()->graph == GR_MOD) {
        for (i = (uint32_t)ui.page + 1u; i < NPAGES && PAGES[i].graph != GR_MOD; i++)
            ;
        if (i < NPAGES && PAGES[i].fam == cur_page()->fam) {
            ui.page = (uint8_t)i;
            page_entered();
            return;
        }
        track_select(song.sel ^ 1u);
    }
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_LFO && PAGES[i].graph == GR_MOD)
            break;
    if (i >= NPAGES)
        return;
    if (ui.perf)
        perf_off();
    ui.page = (uint8_t)i;
    page_entered();
}
static void smk_menu(void)
{
    if (ui.menu) {
        menu_close();
        return;
    }
    ui.menu = 6;
    ui.confirm = 0;
    name_close();
    ui.force = 1;
    song.seq_mode = 0;
}

static uint8_t smk_bank_down, smk_bank_chord;
static uint32_t smk_buttons(uint32_t pressed)
{
    uint32_t banks = (fm1_in.buttons >> SMK_B_KNOB_BANK & 1u) | (fm1_in.buttons >> SMK_B_FADER_BANK & 1u) << 1, up;
    if ((pressed >> SMK_B_BT) & 1u)
        smk_menu();
    if (!ui.menu && !ui.confirm && !name_on()) {
        if ((pressed >> SMK_B_NOTE_REPEAT) & 1u) {
            smk_nr_held = 1;
            smk_nr_used = smk_nr_done = 0;
        }
        if (smk_nr_held && !((fm1_in.buttons >> SMK_B_NOTE_REPEAT) & 1u)) {
            smk_nr_held = 0;
            if (!smk_nr_used) {
                if (ui.perf)
                    perf_leave();
                else
                    perf_enter();
            }
        }
        if ((pressed >> SMK_B_CHORD) & 1u)
            smk_chord_page();
        smk_bank_down |= (uint8_t)(((pressed >> SMK_B_KNOB_BANK) & 1u) | ((pressed >> SMK_B_FADER_BANK) & 1u) << 1);
        if (banks == 3u && !smk_bank_chord) {
            smk_bank_chord = 1;
            smk_matrix();
        }
        up = smk_bank_down & ~banks;
        if (up && !smk_bank_chord) {
            if (up & 1u)
                smk_bank_tap(FAM_LFO);
            else
                smk_bank_tap(FAM_ENV);
        }
    }
    smk_bank_down &= (uint8_t)banks;
    if (!banks)
        smk_bank_chord = 0;
    if ((pressed >> SMK_B_LEFT) & 1u)
        smk_sel_steps--;
    if ((pressed >> SMK_B_RIGHT) & 1u)
        smk_sel_steps++;
    if (!((fm1_in.buttons >> SMK_B_NOTE_REPEAT) & 1u))
        smk_nr_held = 0;
    return pressed & ~SMK_B_EXTRA;
}

static uint8_t smk_fd_on[4], smk_fd_last[4] = {0xFF, 0xFF, 0xFF, 0xFF};
static int16_t smk_fd_wrote[4];
static int32_t smk_fd_value(uint32_t f)
{
    return f < 2u ? trk[f].p[P_LEVEL] : (int32_t)morph_fader_of(f - 2u);
}
static void smk_faders(void)
{
    uint32_t f;
    if (fm1_in.frames < 300u)
        return;
    for (f = 0; f < 4u; f++) {
        int32_t v = fm1_in.fader[f], cur = smk_fd_value(f), last = smk_fd_last[f];
        if (last == 0xFF) {
            smk_fd_last[f] = (uint8_t)v;
            continue;
        }
        if (v == last)
            continue;
        smk_fd_last[f] = (uint8_t)v;
        smk_fader_moved(f);
        if (smk_fd_on[f] && cur != smk_fd_wrote[f])
            smk_fd_on[f] = 0;
        if (!smk_fd_on[f] && ((last <= cur && v >= cur) || (last >= cur && v <= cur) || (v - cur <= 2 && cur - v <= 2)))
            smk_fd_on[f] = 1;
        if (!smk_fd_on[f])
            continue;
        if (f < 2u) {
            trk[f].p[P_LEVEL] = (int16_t)clamp(v, TP[P_LEVEL].min, TP[P_LEVEL].max);
            motion_capture(&trk[f], P_LEVEL, trk[f].p[P_LEVEL]);
        } else {
            morph_act(MQ_FADER, morph_mask(f - 2u), (uint32_t)v, f - 2u);
        }
        smk_fd_wrote[f] = (int16_t)smk_fd_value(f);
    }
}

static void smk_leds(const uint8_t *lit, int playing)
{
    uint32_t i;
    for (i = 0; i < SMK_NLED; i++)
        fm1_led[i] = (uint8_t)((lit[i >> 3] >> (i & 7u)) & 1u);
    fm1_led[SMK_B_NOTE_REPEAT] = (uint8_t)(ui.perf != 0);
    fm1_led[SMK_B_KNOB_BANK] = (uint8_t)(!ui.perf && !ui.menu && cur_page()->fam == FAM_LFO);
    fm1_led[SMK_B_FADER_BANK] = (uint8_t)(!ui.perf && !ui.menu && (cur_page()->fam == FAM_ENV || cur_page()->graph == GR_MOD));
    fm1_led[SMK_B_BT] = (uint8_t)(ui.menu != 0);
    fm1_led[SMK_B_CHORD] = cur_page()->graph == GR_CHORD && !ui.perf && !ui.menu;
    fm1_led[SMK_B_LEFT] = fm1_led[SMK_B_RIGHT] = 0;
    fm1_led[16] = (uint8_t)!playing;
    fm1_led[18] = (uint8_t)(playing != 0);
}

static uint32_t smk_pad_seen;
static void smk_pad_leds(void)
{
    uint32_t p, held = perf_held | (uint32_t)perf_roll_down << PF_ROLLA, fresh = held & ~smk_pad_seen;
    smk_pad_seen = held;
    {
        static uint8_t rn[2];
        uint32_t r;
        for (r = 0; r < 2u; r++)
            if (perf_roll_n[r] != rn[r]) {
                rn[r] = perf_roll_n[r];
                fresh |= PF_BIT(PF_ROLLA + r);
                smk_pad_lit = PF_BIT(PF_ROLLA + r);
                smk_pad_ms = fm1_ms;
            }
    }
    if (fresh)
        smk_pad_block = 0;
    for (p = 0; p < 16u; p++) {
        if ((held >> p) & 1u)
            padled_set(p, 120, 120, 120);
        else
            padled_set(p, 6, 6, 6);
    }
    padled_flush();
}

static void smk_ui_poll(void)
{
    smk_faders();
    smk_pad_leds();
}
