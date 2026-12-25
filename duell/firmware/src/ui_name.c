/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
enum { NK_NONE, NK_USER_SAVE, NK_USER_RENAME, NK_PROJ_SAVE, NK_PROJ_RENAME, NK_PATTERN, NK_SAVE_NAME };
#define NM_LEN 12u
#define NM_TAP_MS 800u
#define NM_REP_MS 450u
#define NM_RATE_MS 90u
enum { NB_LEFT, NB_SPACE, NB_RIGHT, NB_DEL, NB_MODE, NB_NONE };
static const char *const NM_ABC[16] = {"AB", "CD", "EF", "GH", "IJK", "LM", "NO", "PQ", "RS", "TU", "VW", "XYZ",
                                       "123", "456", "789", "0-."};
static const char NM_NUM[17] = "1234567890-._/#+";
static const char NM_SET[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._/#+";
static struct {
    uint8_t kind;
    uint8_t slot;
    uint8_t len, cur;
    uint8_t num;
    uint8_t key;
    uint8_t tap;
    uint8_t rep;
    uint32_t t, rep_t;
    uint8_t cat;
    uint32_t rnd;
    uint32_t sig;
    char s[NM_LEN + 1u];
    char ph[NM_LEN + 1u];
} nm __attribute__((section(".pool")));

#define NM_USER() (nm.kind == NK_USER_SAVE || nm.kind == NK_USER_RENAME)
static int name_on(void) { return nm.kind != NK_NONE; }
static void name_close(void)
{
    if (nm.kind)
        ui.force = 1;
    nm.kind = NK_NONE;
}
static uint32_t keys_mode(void) { return name_on() ? 2u : 0u; }

static const char *nm_group(uint32_t p)
{
    static char one[2];
    if (!nm.num)
        return NM_ABC[p & 15u];
    one[0] = NM_NUM[p & 15u];
    return one;
}
static uint32_t nm_black(uint32_t k)
{
    switch ((k + 5u) % 12u) {
    case 6: return NB_LEFT;
    case 8: return NB_SPACE;
    case 10: return NB_RIGHT;
    case 1: return NB_DEL;
    case 3: return NB_MODE;
    default: return NB_NONE;
    }
}

static void nm_random(void);
static void name_open(uint32_t kind, uint32_t slot)
{
    char b[16];
    nm.kind = (uint8_t)kind;
    nm.slot = (uint8_t)slot;
    nm.num = nm.key = nm.rep = 0;
    b[0] = 0;
    if (kind == NK_USER_SAVE || kind == NK_USER_RENAME) {
        uint32_t e = kind == NK_USER_RENAME ? up_engine(slot) : TSEL->eng_req;
        up_auto_name(nm.ph, e, slot);
        if (kind == NK_USER_RENAME)
            up_name(slot, b);
        else if (slot_of(TSEL) < UP_SLOTS)
            sl_name(slot_of(TSEL), b);
        nm.cat = (uint8_t)(kind == NK_USER_RENAME ? sl_cat(slot) : track_cat(TSEL));
    } else if (kind == NK_SAVE_NAME) {
        str_cpy(nm.ph, "PATCH", sizeof nm.ph);
        if (save_nm[0])
            str_cpy(b, save_nm, sizeof b);
        else
            sound_name(&trk[slot % NTRK], b);
        if (str_eq(b, "INIT"))
            b[0] = 0;
    } else if (kind == NK_PATTERN) {
        char tag[4];
        str_cpy(nm.ph, "PATTERN", sizeof nm.ph);
        pat_label(slot % PS_SLOTS, tag, b);
    } else {
        str_cpy(nm.ph, "MULTI ", sizeof nm.ph);
        mu_label(nm.ph + 6, slot % MU_SLOTS);
        if (kind == NK_PROJ_RENAME)
            project_name(slot, b);
        else
            project_cur_name(b);
    }
    str_cpy(nm.s, b, sizeof nm.s);
    nm.len = nm.cur = (uint8_t)str_len(nm.s);
    if (!nm.len)
        nm_random();
    ui.force = 1;
}

static void nm_commit(void)
{
    if (nm.key) {
        nm.key = 0;
        nm.cur++;
    }
}
static int nm_insert(char c)
{
    uint32_t i;
    if (nm.len >= NM_LEN) {
        ui_message("NAME FULL");
        return 0;
    }
    for (i = nm.len; i > nm.cur; i--)
        nm.s[i] = nm.s[i - 1u];
    nm.s[nm.cur] = c;
    nm.s[++nm.len] = 0;
    return 1;
}
static void nm_white(uint32_t p)
{
    const char *g = nm_group(p);
    uint32_t n = str_len(g);
    if (nm.key == p + 1u && fm1_ms - nm.t < NM_TAP_MS) {
        nm.tap = (uint8_t)((nm.tap + 1u) % n);
        nm.s[nm.cur] = g[nm.tap];
        nm.t = fm1_ms;
        return;
    }
    nm_commit();
    if (!nm_insert(g[0]))
        return;
    if (n > 1u) {
        nm.key = (uint8_t)(p + 1u);
        nm.tap = 0;
        nm.t = fm1_ms;
    } else {
        nm.cur++;
    }
}
static void nm_do(uint32_t f)
{
    uint32_t i;
    nm_commit();
    switch (f) {
    case NB_LEFT:
        if (nm.cur)
            nm.cur--;
        break;
    case NB_RIGHT:
        if (nm.cur < nm.len)
            nm.cur++;
        break;
    case NB_SPACE:
        if (nm_insert(' '))
            nm.cur++;
        break;
    case NB_DEL:
        if (!nm.cur)
            break;
        for (i = --nm.cur; i < nm.len; i++)
            nm.s[i] = nm.s[i + 1u];
        nm.len--;
        break;
    case NB_MODE:
        nm.num ^= 1u;
        break;
    default:
        break;
    }
}
static const char *const NM_RA[64] = {
        "NEON", "GLASS", "AMBER", "SOLAR", "LUNAR", "SILK", "IRON", "PALE",
        "DEEP", "WILD", "QUIET", "SLOW", "GOLD", "BLUE", "DUSTY", "HAZY",
        "NASTY", "DARK", "MAD", "SCARY", "SWEET", "ACID", "TOXIC", "NITRO",
        "XENON", "ARGON", "ETHYL", "OZONE", "KINKY", "LUSTY", "NAKED", "HORNY",
        "SAUCY", "WET", "GORY", "EERIE", "DEAD", "FOUL", "GRIM", "EVIL",
        "ASYNC", "NULL", "LOGIC", "CACHE", "ROOT", "FERAL", "ROGUE", "RUDE",
        "DIRTY", "FUNKY", "TIGHT", "LOOPY", "SWUNG", "MUDDY", "RUSTY", "BAKED",
        "HIGH", "WIRED", "DOPE", "BASED", "EDGY", "BROKE", "REBEL", "RED"};
static const char *const NM_RB[64] = {
        "DRIFT", "PULSE", "ORBIT", "RIVER", "HARBOR", "TIDE", "ECHO", "GARDEN",
        "SIGNAL", "MIRROR", "GROOVE", "RHYTHM", "STOMP", "SWING", "DIRT", "CLOUD",
        "BLOOM", "PUNKS", "SLIME", "SNAIL", "AI", "HUNTER", "ETHER", "ALKALI",
        "ENZYME", "RESIN", "OXIDE", "PLASMA", "ORGY", "LUST", "NYMPH", "STRIP",
        "GHOUL", "CRYPT", "ZOMBIE", "COFFIN", "SKULL", "BLOOD", "MAGGOT", "BUFFER",
        "KERNEL", "SOCKET", "OPCODE", "STACK", "TENSOR", "DAEMON", "GOBLIN", "FUNGUS",
        "SPLIFF", "STASH", "SHROOM", "DEALER", "BANKER", "TAXMAN", "UNION", "STRIKE",
        "PROFIT", "DEBT", "RENT", "CRINGE", "IRONY", "BOSS", "CULT", "JOINT"};
static void nm_random(void)
{
    char b[NM_LEN + 1u];
    uint32_t x;
    do {
        x = nm.rnd ? nm.rnd : fm1_ms * 2654435761u | 1u;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        nm.rnd = x;
        str_cpy(b, NM_RA[x & 63u], sizeof b);
        str_cpy(b + str_len(b), " ", 2);
        str_cpy(b + str_len(b), NM_RB[(x >> 6) & 63u], sizeof b - str_len(b));
    } while (str_eq(b, nm.s));
    str_cpy(nm.s, b, sizeof nm.s);
    nm.len = nm.cur = (uint8_t)str_len(nm.s);
}
static void nm_knob(uint32_t k, int32_t s)
{
    int32_t i, n = (int32_t)sizeof NM_SET - 1;
    nm_commit();
    if (k == 3u) {
        nm_random();
        return;
    }
    if (k == 2u) {
        if (NM_USER())
            nm.cat = (uint8_t)clamp((int32_t)nm.cat + s, CAT_BASS, CAT_OTHER);
        else
            nm_random();
        return;
    }
    if (k == 0u) {
        nm.cur = (uint8_t)clamp((int32_t)nm.cur + s, 0, nm.len);
        return;
    }
    if (nm.cur == nm.len && !nm_insert(' '))
        return;
    for (i = 0; i < n && NM_SET[i] != nm.s[nm.cur]; i++)
        ;
    i = i < n ? i : 0;
    nm.s[nm.cur] = NM_SET[((i + s) % n + n) % n];
}

static void name_ok(void)
{
    char b[NM_LEN + 1u];
    uint32_t a = 0, z;
    nm_commit();
    for (z = nm.len; z && nm.s[z - 1u] == ' '; z--)
        ;
    while (a < z && nm.s[a] == ' ')
        a++;
    for (z -= a, b[z] = 0; z--;)
        b[z] = nm.s[a + z];
    if (nm.kind != NK_PATTERN && nm.kind != NK_SAVE_NAME && transport_busy()) {
        ui_message("STOP TO SAVE");
        return;
    }
    if (nm.kind == NK_SAVE_NAME) {
        uint32_t trk2 = nm.slot;
        str_cpy(save_nm, b, sizeof save_nm);
        name_close();
        confirm_open(CF_SAVE_OVER, trk2);
        return;
    }
    switch (nm.kind) {
    case NK_USER_SAVE:
        up_ui_named(2, nm.slot, b, nm.cat);
        break;
    case NK_USER_RENAME:
        up_ui_named(3, nm.slot, b, nm.cat);
        break;
    case NK_PATTERN:
        pslot_save_ui(nm.slot, b[0] ? b : "SAVED");
        break;
    case NK_PROJ_SAVE:
        project_save_as(nm.slot, b);
        break;
    default:
        project_rename(nm.slot, b);
        break;
    }
    name_close();
}

static void name_input(uint32_t notes, uint32_t oct)
{
    uint32_t k;
    int32_t s;
    song.grid = 2;
    if (nm.key && fm1_ms - nm.t >= NM_TAP_MS)
        nm_commit();
    for (k = 0; k < 27u; k++) {
        if (!((notes >> k) & 1u))
            continue;
        if (!key_black(k)) {
            nm_white(key_place(k));
            continue;
        }
        nm_do(nm_black(k));
        if (nm_black(k) == NB_LEFT || nm_black(k) == NB_RIGHT || nm_black(k) == NB_DEL) {
            nm.rep = (uint8_t)(k + 1u);
            nm.rep_t = fm1_ms + NM_REP_MS;
        }
    }
    if (nm.rep && !((fm1_in.notes >> (nm.rep - 1u)) & 1u))
        nm.rep = 0;
    else if (nm.rep && (int32_t)(fm1_ms - nm.rep_t) >= 0) {
        nm_do(nm_black(nm.rep - 1u));
        nm.rep_t = fm1_ms + NM_RATE_MS;
    }
    for (k = 0; k < 4u; k++)
        if ((s = panel_enc(EN_K1 + k)) != 0)
            nm_knob(k, s);
    enc_drop();
    if (oct & 2u)
        name_ok();
    else if (oct & 1u) {
        if (nm.kind == NK_SAVE_NAME) {
            uint32_t trk2 = nm.slot;
            name_close();
            confirm_open(CF_SAVE_OVER, trk2);
        } else {
            name_close();
        }
    }
}

static uint32_t name_leds(void)
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++)
        if (key_black(k) && nm_black(k) != NB_NONE)
            m |= 1u << k;
    return m;
}

#define NM_CX(i) (12 + 18 * (int32_t)(i))
static void nm_title(char *b)
{
    str_cpy(b, nm.kind == NK_USER_SAVE || nm.kind == NK_PROJ_SAVE ? "SAVE " : "NAME ", 8);
    if (nm.kind == NK_PATTERN)
        str_cpy(b + 5, "PATTERN", 12);
    else if (nm.kind == NK_SAVE_NAME)
        up_slot_label(b + 5, ui.svs % UP_SLOTS);
    else if (nm.kind <= NK_USER_RENAME)
        up_slot_label(b + 5, nm.slot);
    else
        str_cpy(b + 5, nm.ph, 12);
}
static void nm_draw_field(void)
{
    char b[24];
    uint32_t i, empty = nm.len == 0u;
    cv_begin(240, CARD_H, T_BG);
    fmt_int(b, nm.len);
    str_cpy(b + str_len(b), "/12", 4);
    cv_text_r(231, 2, &AF_S, b, nm.len >= NM_LEN ? T_ACCENT : T_DIM, T_BG);
    if (NM_USER())
        cv_text_r(231 - text_w(&AF_S, b) - 10, 2, &AF_S, CAT_NAME[nm.cat % CAT_N], vt(T_THEME, T_BG), T_BG);
    for (i = 0; i < NM_LEN; i++) {
        int32_t x = NM_CX(i);
        char c[2] = {empty ? nm.ph[i] : i < nm.len ? nm.s[i] : 0, 0};
        uint16_t bg = T_BG, fg = empty ? T_DIM : T_TEXT;
        if (i == nm.cur && nm.key) {
            cv_rrect(x, 18, 18, 22, 3, T_THEME, T_BG);
            bg = T_THEME;
            fg = T_INK;
        } else if (i == nm.cur) {
            cv_rrect(x, 18, 18, 22, 4, T_ACCENT, T_BG);
            cv_rrect(x + 2, 20, 14, 18, 2, T_BG, T_ACCENT);
        }
        if (!c[0] || (c[0] == ' ' && i >= nm.len)) {
            if (i != nm.cur)
                cv_rrect(x + 4, 37, 10, 2, 1, T_RAISE, T_BG);
        } else if (c[0] == ' ') {
            cv_rect(x + 8, 28, 2, 2, bg == T_THEME ? T_INK : T_DIM);
        } else {
            GFX_HOOK_ALIGN(x, 18, x + 18, 40, AL_HV, "name field letter in its cell");
            cv_text_in(x, 18 + CAP_IN(M, 22), 18, &AF_M, c, fg, bg);
        }
    }
    if (nm.cur >= NM_LEN)
        cv_rrect(NM_CX(NM_LEN) + 1, 18, 3, 22, 1, T_ACCENT, T_BG);
    cv_blit(0, Y_LABEL);
}
static void nm_draw_panel(void)
{
    static const char *const FN[5] = {"F#", "G#", "A#", "C#", "D#"};
    uint32_t i;
    CV_BANDS(240, H_GRAPH, T_BG) {
        cv_bg = T_BG;
        if (nm.key) {
            const char *g = nm_group(nm.key - 1u);
            uint32_t n = str_len(g);
            for (i = 0; i < n; i++) {
                int32_t x = 10 + 26 * (int32_t)i;
                char c[2] = {g[i], 0};
                int typed = i == nm.tap, next = i == (nm.tap + 1u) % n;
                uint16_t f = typed ? T_THEME : T_BG;
                cv_rrect(x, 4, 22, 22, 4, f, T_BG);
                GFX_HOOK_ALIGN(x, 4, x + 22, 26, AL_HV, "name cycling letter in its cell");
                cv_text_in(x, 4 + CAP_IN(M, 22), 22, &AF_M, c, typed ? T_INK : next ? T_ACCENT : T_TEXT, f);
            }
            cv_text_on(14 + 26 * (int32_t)n, 8, &AF_S, "TAP AGAIN: NEXT", T_MID, T_BG);
        } else {
            cv_text_on(10, 8, &AF_S, nm.num ? "ONE TAP, ONE CHARACTER" : "TAP AGAIN: NEXT LETTER", T_MID, T_BG);
        }
        cv_text_r(230, 8, &AF_S, nm.num ? "123" : "ABC", vt(T_THEME, T_BG), T_BG);
        GFX_HOOK_ALIGN(3, 0, 237, 0, AL_H | AL_CELLS | AL_N(8), "name keys' row in the panel");
        for (i = 0; i < 16u; i++) {
            int32_t x = 9 + 28 * (int32_t)(i % 8u), y = i < 8u ? 31 : 54;
            int act = nm.key == i + 1u;
            uint16_t f = act ? T_THEME : T_BG;
            const char *g = nm_group(i);
            cv_rrect(x, y, 26, 20, 4, f, T_BG);
            GFX_HOOK_ALIGN(x, y, x + 26, y + 20, AL_HV, "name white key letters centred");
            cv_text_in(x, y + CAP_IN(S, 20), 26, &AF_S, g, act ? T_INK : T_TEXT, f);
        }
        for (i = 0; i < 5u; i++) {
            int32_t x = 9 + 45 * (int32_t)i, y = 80;
            if (!i)
                GFX_HOOK_ALIGN(3, 0, 237, 0, AL_H | AL_CELLS | AL_N(5), "name keys' row in the panel");
            GFX_HOOK_ALIGN(0, y, 0, y + 36, AL_V | AL_N(2), "name black key name + use centred up/down");
            GFX_HOOK_ALIGN(x, 0, x + 42, 0, AL_H | AL_PASS, "name black key name / use centred across");
            cv_text_in(x, y + 2, 42, &AF_S, FN[i], T_TEXT, T_BG);
            GFX_HOOK_ALIGN(x, 0, x + 42, 0, AL_H | AL_PASS, "name black key name / use centred across");
            if (i == NB_LEFT || i == NB_RIGHT)
                cv_text_in(x, y + 18, 42, &AF_S, i == NB_LEFT ? "<" : ">", T_TEXT, T_BG);
            else
                cv_text_in(x, y + 18, 42, &AF_S, i == NB_SPACE ? "SPACE" : i == NB_DEL ? "DEL" : nm.num ? "ABC" : "123",
                          T_TEXT, T_BG);
        }
        cv_blit(0, Y_GRAPH + (uint32_t)cv_by);
    }
}
static void nm_draw_foot(void)
{
    khint_t a[3], b[4];
    int ok = nm.kind == NK_PATTERN || nm.kind == NK_SAVE_NAME || !transport_busy();
    a[0] = (khint_t){KC_OCTUP, nm.kind == NK_SAVE_NAME ? "OK" : nm.kind == NK_USER_SAVE || nm.kind == NK_PROJ_SAVE || nm.kind == NK_PATTERN ? "SAVE" : "RENAME"};
    a[1] = (khint_t){KC_OCTDN, "CANCEL"};
    a[2] = (khint_t){KC_K4, "RANDOM"};
    b[0] = (khint_t){KC_K1, "MOVE"};
    b[1] = (khint_t){KC_K2, "CHAR"};
    b[2] = NM_USER() ? (khint_t){KC_K3, "CAT"} : (khint_t){KC_KEYS, "TYPE"};
    b[3] = (khint_t){KC_KEYS, "TYPE"};
    cv_begin(240, H_FOOT, T_BG);
    cv_key_row(8, 232, 2, a, 3, ok ? 7u : 6u, T_BG);
    cv_key_row(8, 232, 21, b, NM_USER() ? 4u : 3u, 15u, T_BG);
    cv_blit(0, Y_FOOT);
}
static void name_draw(void)
{
    uint8_t st[8] = {nm.kind, nm.slot, nm.len, nm.cur, nm.num, nm.key, nm.tap, nm.cat};
    uint32_t sig = fnv(fnv(2166136261u, st, sizeof st), nm.s, sizeof nm.s) + ux.gen * 7919u +
                   (uint32_t)transport_busy() * 104729u;
    if (ui.force) {
        draw_frame();
        nm.sig = ~sig;
    }
    draw_head();
    if (sig != nm.sig) {
        nm.sig = sig;
        nm_draw_field();
        nm_draw_panel();
        nm_draw_foot();
    }
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    ui.force = 0;
}
