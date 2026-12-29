/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 CoralFlower contributors; Coral37 contributors */
/* Coral37's main screen: the chord in large letters, what is on, and the 37 keys with the notes that sound. And the
 * key drawing the other pages show under their picture. Included by cf_screens.c.
 *
 *   y   0..15   the sound, the battery
 *   y  16..143  the colour of the chord (smk_field); on it
 *   y  34..116  the chord's name and its notes
 *   y  98..141  the control moved last, its name and value, for a second; else what is on
 *   y 152..231  the 37 keys, C3 .. C6 */

#define SMK_KX 10                                /* 22 white keys, 10 px each */
#define SMK_KW 10
static int smk_key_x(int k)                      /* a white key's left edge, a black key's centre */
{
    static const uint8_t W[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    return SMK_KX + (k / 12 * 7 + W[k % 12]) * SMK_KW;
}
/* which of the 37 keys note n is: in the octave the keys play now; a note beyond them on the nearest key of its name */
static int smk_key_of(int n)
{
    n -= 48 + 12 * cs.chord.octave;
    while (n < 0)
        n += 12;
    while (n > 36)
        n -= 12;
    return n;
}
/* what SCALE says about a key (its pitch class): the chord on it in the scale. 0 no colour: SCALE is off or the scale is
 * chromatic; 1 major, 2 minor, 3 another (diminished, augmented), 4 in the scale, without such a chord (all of them, GLOBE >
 * KEYS Plain); 5 not in the scale. The round has five notes of its own: 4 or 5. Seven notes: thirds from the scale's own notes. Fewer or more: the triad that fits
 * in, major before minor */
static uint32_t smk_key_tint(int pc)
{
    int sc = cs.chord.scale, i = pc - cs.chord.tonic, idx, b, t3, t5;
    if (smk_rd.on)
        return RND_LAND[pc] == pc ? 4u : 5u;
    if (cs.chord.quantize == CF_Q_OFF || cf_scale_size(sc) == 12)
        return 0;
    if ((idx = cf_scale_index(sc, i)) < 0)
        return 5;
    if (smk_key_col() == 2u)
        return 4;
    if (cf_scale_size(sc) == 7) {
        b = cf_scale_step(sc, idx);
        t3 = cf_scale_step(sc, idx + 2) - b;
        t5 = cf_scale_step(sc, idx + 4) - b;
        return t5 != 7 ? 3u : t3 == 4 ? 1u : t3 == 3 ? 2u : 3u;
    }
    if (cf_scale_index(sc, i + 7) < 0)
        return 4;
    return cf_scale_index(sc, i + 4) >= 0 ? 1u : cf_scale_index(sc, i + 3) >= 0 ? 2u : 4u;
}
#define SMK_BLACK(k) ((0x54A >> ((k) % 12)) & 1)
/* the key that sounds when a finger presses key k: with SCALE on the nearest one in it (cf_chord.c cf_key_root_note), in
 * the round one of its five (cf_round.c rnd_key) */
static int smk_key_to(int k)
{
    int n;
    if (smk_rd.on)
        return k - k % 12 + RND_LAND[k % 12];
    if (cs.chord.quantize == CF_Q_OFF)
        return k;
    n = cf_snap(cs.chord.scale, cs.chord.tonic, 48 + k, !SMK_BLACK(k)) - 48;
    return n < 0 ? n + 12 : n > 36 ? n - 12 : n;
}
static uint64_t smk_keys_lit(void)               /* the keys whose notes sound */
{
    const uint8_t *nt = cf_sn.out.sounding && cf_sn.out.n ? cf_sn.out.note : cf_sn.sq_dnote;
    int i, n = cf_sn.out.sounding && cf_sn.out.n ? cf_sn.out.n : cf_sn.sq_dn;
    uint64_t lit = 0;
    for (i = 0; i < n && cu_name_live; i++)
        lit |= 1ull << smk_key_of(nt[i]);
    return lit;
}
/* The arpeggio's note now; the key that a finger makes sound (green, as on the desk page); a note that plays with it; else
 * the scale's colour. Each finger has a dot: dark on a key that sounds itself, green on one that is not in the scale, while
 * the key that sounds instead is green */
static void smk_draw_keys(int y, int h)
{
    uint64_t lit = smk_keys_lit(), down = fm1_in.keys, go = 0;
    uint8_t tint[12];
    int k, i, pass, arp = -1;
    for (i = 0; i < 12; i++)
        tint[i] = (uint8_t)smk_key_tint(i);
    if (cu_name_live && cf_sn.arp_on && cf_sn.arp_n && cf_sn.out.sounding)
        arp = smk_key_of(cf_sn.arp_note);
    for (k = 0; k < 37; k++)
        if ((down >> k) & 1u)
            go |= 1ull << smk_key_to(k);
    for (pass = 0; pass < 2; pass++)
        for (k = 0; k < 37; k++) {
            int black = SMK_BLACK(k), x = smk_key_x(k) - (black ? 3 : 0), kw = black ? 5 : SMK_KW - 1, kh = black ? h * 5 / 8 : h, w;
            uint8_t c, t = tint[k % 12];
            if (black != pass)
                continue;
            c = arp == k ? SMK_DC(3) : ((go >> k) & 1u) ? SMK_KEYG : ((lit >> k) & 1u) ? FL_INK :
                t == 5u ? SMK_KEYX(black) : t ? SMK_KEYT(t - 1u, (uint32_t)black) : black ? SMK_KEYB : SMK_KEYC;
            if (black)
                fb_rect(x - 1, y, 7, kh + 1, FL_BG);
            fb_rect(x, y, kw, kh, c);
            if ((down >> k) & 1u) {
                w = smk_key_to(k) == k ? 3 : 5;
                fb_rect(x + (kw - w) / 2, y + kh - 3 - w, w, w, w == 3 ? FL_BG : SMK_KEYG);
            }
        }
}

/* the colour behind a chord's name: how it feels, as on the teaching page (its colours); none: the dark screen. Four
 * colours of its own over the round's: the field, the ink, a paler ink, a chip.
 * A new colour comes in over SMK_FADE ms from the one on the screen, as on that page (its CSS ease-out); at once when
 * the main screen was away. The ink turns where the field is as far from the light one as from the dark. Only this part
 * of the screen is sent again meanwhile (cf_present reads the keys and pads between the rows) */
#define SMK_FADE 350u
#define SMK_FLD 80u
enum { FLD_BG = SMK_FLD, FLD_INK, FLD_INK2, FLD_CHIP, FLD_CARD, FLD_LINE, FLD_CLEF = 183 };   /* (the last three: the staff's) */
static uint8_t smk_fld;                          /* the one shown: SMF_* */
static void smk_field(uint32_t f)
{
    static const uint8_t MIX[7] = {0, 255, 215, 38, 160, 60, 135};   /* of the ink, in 255; the staff: of the dark, then of a light on that */
    static const uint8_t INK[2][3] = {{37, 29, 24}, {253, 246, 234}};   /* on a light field, on a dark one */
    static uint8_t from[3], cur[3];              /* the colour a fade began with, the one shown */
    static uint32_t t0, seen;
    uint32_t i, k, chg = 0, t = cu.now, u, dark;
    if (f != smk_fld) {
        for (k = 0; k < 3u; k++)
            from[k] = cur[k];
        t0 = t - 25u;                            /* (this frame is a first step already) */
    }
    if (t - seen > 300u)                         /* (the main screen was away) */
        t0 = t - SMK_FADE;
    seen = t;
    smk_fld = (uint8_t)f;
    u = t - t0 < SMK_FADE ? (t - t0) * 256u / SMK_FADE : 256u;
    u = u * (7u * 256u - 3u * u) >> 10;          /* ease-out: 0 .. 256 */
    for (k = 0; k < 3u; k++)
        cur[k] = (uint8_t)((from[k] * (256u - u) + (f ? smk_pal->kind[f - 1u][k] : 0u) * u) >> 8);
    if (u == 256u)
        t0 = t - SMK_FADE;                       /* (the clock may wrap) */
    dark = cur[0] * 77u + cur[1] * 150u + cur[2] * 29u < 118u << 8;
    for (i = 0; i < 7u; i++) {
        uint32_t c[3], v, at = i < 6u ? SMK_FLD + i : FLD_CLEF;
        uint16_t s;
        for (k = 0; k < 3u; k++)
            c[k] = i < 4u ? (cur[k] * (255u - MIX[i]) + INK[dark][k] * MIX[i]) / 255u :
                   (cur[k] * (255u - MIX[4]) / 255u * (i > 4u ? 255u - MIX[i] : 255u) + INK[1][k] * (i > 4u ? MIX[i] : 0u)) / 255u;
        v = (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3;
        s = (uint16_t)(v >> 8 | (v & 0xFFu) << 8);
        if (!f && u == 256u && i < 2u)
            s = fb_lut[i ? FL_INK : FL_BG];
        chg |= fb_lut[at] != s;
        fb_lut[at] = s;
    }
    if (chg)
        for (i = FB_TX; i < 9u * FB_TX; i++)
            fb_hash[i] = ~fb_hash[i];
}
#include "cf_smkw.c"                             /* the staff */
/* the large letters: the pixel ones of the whole screen, up to seven times as large. A word with its signs (a sharp or a
 * flat is one after a note's letter or before a number), its width; drawn with its capitals' top (or, foot 1, its
 * baseline) at y */
static void smk_signs(const char *in, char *o)   /* o: as long as in */
{
    for (; *in; in++, o++)
        *o = *in == '#' ? (char)0x80 : *in == 'b' ? (char)0x81 : *in;   /* (every b in a chord's name is a flat) */
    *o = 0;
}
static int smk_big_w(const char *s, int sc)
{
    char b[52];
    smk_signs(s, b);
    return fb_text_w(&CF_FONT_UI, b, sc);
}
static void smk_big(int x, int y, const char *s, int sc, int foot)
{
    char b[52];
    smk_signs(s, b);
    fb_text(&CF_FONT_UI, x, y - (foot ? 11 : 3) * sc, b, FLD_INK, sc);
}

/* the chord's name: its root large; beside it, above, what kind it is, and under that what is added and the bass */
static void smk_draw_name(void)
{
    char s[20];
    int n, x, w, sc, k, W = tour.step || smk_staff_off() ? 240 : 240 - SMK_WX - SMK_WW, X = 240 - W;   /* (the room at the right of the staff) */
    if (!cu_name[0] && smk_pna.on) {             /* .. as notes, in the colours that they have there */
        fb_text_c(&CF_FONT_UI, 120, 26, "The pads play notes", FL_INK3, 1);
        for (k = 0; k < 16; k++) {
            static const uint8_t C[8] = {SMK_DC(0), SMK_FC(5), SMK_DC(1), SMK_DC(5), SMK_DC(4), SMK_DC(2), SMK_DC(3), SMK_DC(6)};   /* (smk_rd_col's) */
            char a[4];
            x = 5 + (k & 7) * 29;
            w = 46 + (k >> 3) * 22;
            cf_pc_name((int)(smk_pn_note((uint32_t)k) % 12u), &cu_spell, a);
            fb_rbox(x, w, 27, 19, 2, C[smk_pn_hue((uint32_t)k)]);
            if (!(k & 7) || cf_scale_step(cs.chord.scale, k & 7) == 12) {   /* (the key's own note: framed) */
                fb_rframe(x - 1, w - 1, 29, 21, FL_INK);
                fb_rframe(x, w, 27, 19, FL_INK);
            }
            fb_text_c(&CF_FONT_UI, x + 13, w + 3, a, FL_BG, 1);
        }
        fb_text_c(&CF_FONT_UI, 120, 98, SMK_PRESS() ? SMK_PN_HINT[smk_pn.gest] : "", FL_INK2, 1);
        return;
    }
    if (!cu_name[0]) {                           /* nothing played yet: what the pads are, as they lie */
        static const char *const P[16] = {"DIM", "MIN", "MAJ", "SUS", "KICK", "SNR", "CLAP", "HAT",
                                          "6", "m7", "M7", "9", "OPEN", "TOM", "RIM", "BELL"};
        const char *const *pet = smk_pet() ? SMK_PET[trk[CF_PART_CHORD].p[P_E0] & 1] : 0;
        fb_text_c(&CF_FONT_UI, 62, 26, "Chord pads", FL_INK3, 1);
        fb_text_c(&CF_FONT_UI, 178, 26, pet ? "Drums, animals" : "Drum pads", FL_INK3, 1);
        for (k = 0; k < 16; k++) {
            x = 5 + (k & 7) * 29 - ((k & 7) > 3 ? 0 : 3);
            w = 46 + (k >> 3) * 22;
            n = pet && k > 11 ? (k & 3) + 1 : 0;
            sc = (k & 7) < 4 ? (cf_sn.out.buttons >> ((k >> 3) * 4 + (k & 3))) & 1 :   /* (the chord pad that is on) */
                 k == 15 && smk_piano() ? smk_sus : n && trk[CF_PART_CHORD].p[P_E0 + 1] && ((trk[CF_PART_CHORD].p[P_E0 + 1] - 1) & 3) + 1 == n;   /* (the call that the keys play) */
            sc |= tour_pad((uint32_t)((k >> 3) * 4 + (k & 3) + ((k & 7) > 3 ? 8 : 0))) && tour_blink();
            {                                    /* (each in the colour that the pad has; on: in a white frame) */
                uint32_t i = (uint32_t)((k >> 3) * 4 + (k & 3)), f = SMK_PAD_FIELD[i], hold = k == 15 && smk_piano();
                uint8_t c = (k & 7) < 4 ? SMK_FC(f) : hold ? cf_panel(2) : SMK_DC(i);
                int light = hold || ((k & 7) < 4 && (f == SMF_DIM || f == SMF_MIN));
                fb_rbox(x, w, 27, 19, 2, c);
                if (sc) {
                    fb_rframe(x - 1, w - 1, 29, 21, FL_INK);
                    fb_rframe(x, w, 27, 19, FL_INK);
                }
                fb_text_c(&CF_FONT_UI, x + 13, w + 3, n ? pet[n - 1] : hold ? "HOLD" : P[k], light ? FL_INK : FL_BG, 1);
            }
        }
        return;
    }
    if (cu_name_single) {
        for (sc = 6; sc > 3 && smk_big_w(cu_name, sc) > W - 8; sc--)
            ;
        w = smk_big_w(cu_name, sc);
        if (w <= W - 8) {
            smk_big(X + W / 2 - w / 2, (X ? 72 : 62) - 4 * sc, cu_name, sc, 0);
        } else {                                 /* (many: in two lines) */
            char u[sizeof cu_name];
            str_cpy(u, cu_name, sizeof u);
            for (k = (int)str_len(u) / 2; u[k] && u[k] != ' '; k++)
                ;
            n = u[k] != 0;
            u[k] = 0;
            if (smk_big_w(u, sc) > W - 4 || (n && smk_big_w(u + k + 1, sc) > W - 4))
                sc = 2;
            if (smk_big_w(u, sc) > W - 4 || (n && smk_big_w(u + k + 1, sc) > W - 4))
                W = 240, X = 0;
            smk_big(X + W / 2 - smk_big_w(u, sc) / 2, 34, u, sc, 0);
            if (n)
                smk_big(X + W / 2 - smk_big_w(u + k + 1, sc) / 2, 66, u + k + 1, sc, 0);
        }
    } else {
        const char *a = cu_ch.q[0] ? cu_ch.q : cu_ch.t;    /* (the upper line) */
        char u[40];                              /* (the lower one) */
        int lo = 2;
        u[0] = 0;
        if (cu_ch.q[0])
            ch_put(u, sizeof u, cu_ch.t);
        if (cu_ch.b[0]) {
            ch_put(u, sizeof u, "/");
            ch_put(u, sizeof u, cu_ch.b);
        }
again:
        k = 7;                                   /* (the root; the lines beside it: as large as there is room) */
        for (sc = 3; sc > 1; sc--) {
            for (k = 7; k > (W < 240 && sc < 3 ? 4 : 5) && smk_big_w(cu_ch.r, k) + (smk_big_w(a, sc) > smk_big_w(u, lo) ? smk_big_w(a, sc) : smk_big_w(u, lo)) > W - 2; k--)
                ;
            if (smk_big_w(cu_ch.r, k) + smk_big_w(a, sc) <= W - 2)
                break;
        }
        n = smk_big_w(cu_ch.r, k);
        if (n + smk_big_w(u, 3) <= W - 2)
            lo = 3;
        else if (n + smk_big_w(u, 2) > W)
            lo = 1;
        w = smk_big_w(a, sc);
        w = w > smk_big_w(u, lo) ? w : smk_big_w(u, lo);
        if (n + w > W && W < 240) {              /* (a long name: without the staff) */
            W = 240, X = 0;
            lo = 2;
            goto again;
        }
        x = X + (n + w < W - 4 ? W / 2 - (n + w) / 2 : 2);
        smk_big(x, 90, cu_ch.r, k, 1);
        smk_big(x + n, 90 - 8 * k, a, sc, 0);
        smk_big(x + n, 90, u, lo, 1);
    }
    if (X)
        smk_w_draw();
    if (cu_name_live && !cu_name_single) {   /* its notes, low to high */
        const uint8_t *nt = cf_sn.out.sounding && cf_sn.out.n ? cf_sn.out.note : cf_sn.sq_dnote;
        int cnt = cf_sn.out.sounding && cf_sn.out.n ? cf_sn.out.n : cf_sn.sq_dn, i, j, last = -1;
        char t[40], a[4];
        t[0] = 0;
        n = 104;
        for (i = 0; i < cnt; i++) {
            int nx = 128;
            for (j = 0; j < cnt; j++)
                if (nt[j] > last && nt[j] < nx)
                    nx = nt[j];
            if (nx > 127 || str_len(t) > 32u)
                break;
            last = nx;
            smk_ch_note(&cu_ch, cu_sp(), (uint32_t)nx % 12u, a);
            fb_signs(a, s, sizeof s);
            if (t[0] && X && fb_text_w(&CF_FONT_UI, t, 1) > W - 28) {   /* (many: a second line) */
                fb_text_c(&CF_FONT_UI, X + W / 2, 96, t, FLD_INK2, 1);
                t[0] = 0;
                n = 109;
            } else if (t[0]) {
                str_cpy(t + str_len(t), "  ", 3);
            }
            str_cpy(t + str_len(t), s, 4);
        }
        fb_text_c(&CF_FONT_UI, X + W / 2, n, t, FLD_INK2, 1);
    }
}

static int smk_chip(int x, const char *s, uint8_t fill, uint8_t ink)
{
    int w = fb_text_w(&CF_FONT_UI, s, 1) + 8;
    if (x + w > 236)
        return x;
    fb_rbox(x, 126, w, 14, 2, fill);
    fb_text(&CF_FONT_UI, x + 4, 127, s, ink, 1);
    return x + w + 4;
}
/* what is on, in words, when no control moves: nothing at the start */
static void smk_draw_state(void)
{
    char b[28];
    int x = 6;
    uint8_t chip = smk_fld ? FLD_CHIP : cf_panel(2), ink = FLD_INK;
    if (sqk.on) {
        str_cpy(b, cf_sn.sq_cin || !sqk.seen ? "Count in" : "Record bar ", sizeof b);
        if (!cf_sn.sq_cin && sqk.seen)
            kint(b + str_len(b), cf_sn.sq_n + 1, " of 8");
        x = smk_chip(x, b, FL_C(FL_R_FIRE, 2), FL_INK);
    } else if (cf_sn.sq_on) {
        str_cpy(b, "Pattern ", sizeof b);
        b[8] = (char)('A' + cf_sn.sq_pat % SQ_NPAT);
        b[9] = 0;
        x = smk_chip(x, cf_sn.sq_song ? "Song" : b, smk_fld ? FLD_INK : C_ACC(1), smk_fld ? FLD_BG : FL_BG);
    } else if (cf_sn.dm_on) {
        str_cpy(b, DM_RHY[cf_sn.dm_r % DM_N].name, sizeof b);
        if (cf_sn.dm_next < DM_N && cf_sn.dm_next != cf_sn.dm_r) {
            str_cpy(b + str_len(b), " > ", 4);
            str_cpy(b + str_len(b), DM_RHY[cf_sn.dm_next].name, (uint32_t)(sizeof b - str_len(b)));
        }
        x = smk_chip(x, b, smk_fld ? FLD_INK : C_ACC(1), smk_fld ? FLD_BG : FL_BG);
    }
    if (cs.chord.algo == CF_ALG_TOP_LOCK && cf_sn.out.buttons) {
        str_cpy(b, smk_type_name(), sizeof b);
        str_cpy(b + str_len(b), " chords", 8);
        x = smk_chip(x, b, chip, ink);
    }
    if (cu.arp_on)
        x = smk_chip(x, CF_ARP_NAME[cs.arp.mode % CF_ARP_NMODES], chip, ink);
    if (cs.chord.quantize != CF_Q_OFF) {
        kpc(b, cs.chord.tonic);
        str_cpy(b + str_len(b), " ", 2);
        str_cpy(b + str_len(b), CF_SCALES[cs.chord.scale].shrt, 8);
        x = smk_chip(x, b, chip, ink);
    }
    if (cs.chord.octave) {
        str_cpy(b, cs.chord.octave > 0 ? "Oct +" : "Oct ", 8);
        kint(b + str_len(b), cs.chord.octave, 0);
        smk_chip(x, b, chip, ink);
    }
}
/* at rest, under the pads' names: where to begin */
static void smk_draw_begin(void)
{
    int busy = sqk.on || cu.arp_on || cs.chord.quantize != CF_Q_OFF || cs.chord.octave || cf_sn.sq_on || cf_sn.dm_on ||
               (cs.chord.algo == CF_ALG_TOP_LOCK && cf_sn.out.buttons), y = busy ? 90 : 94, x;
    x = draw_chip_text(6, y, "[<] [>] sound", FL_INK2);
    draw_chip_text(6 + x + 12, y, cf_sn.sq_on || cf_sn.dm_on ? "[PLAY] stop" : smk_seq_last && sqk.last < SQ_NPAT && sq_has(sqk.last) ?
                   "[PLAY] your music" : "[PLAY] a beat", FL_INK2);
    draw_chip_text(6, y + 17, "[REC] the round", FL_INK2);
    if (!busy)                                   /* (else what is on stands there) */
        draw_chip_text(6, y + 34, "[GLO] hold: first steps", FL_INK2);
}
/* the first steps (cf_smkt.c): the step's words, and how many there are */
static void smk_draw_tour(void)
{
    uint32_t i;
    if (tour.step == TOUR_N)                     /* (in the round only: smk_draw_round) */
        return;
    fb_rbox(6, 116, 228, 28, 3, cf_panel(2));
    draw_chip_text_c(117, tour.yes ? "Yes!" : TOUR[tour.step - 1u], tour.yes ? C_ACC(0) : FL_INK);
    if (tour.step == 1u && !tour.yes) {
        draw_chip_text_c(130, "[PATCH] skips the first steps", FL_INK3);
        return;
    }
    for (i = 0; i < TOUR_N; i++)
        fb_rect(120 - (int)TOUR_N * 6 + (int)i * 12, 134, 8, 4, i + 1u < tour.step + tour.yes ? C_ACC(1) : i + 1u == tour.step ? FL_INK : FL_BG3);
}
static void rd_tour(void)                        /* .. the last one, beside the round */
{
    if (tour.yes) {
        fb_text(&CF_FONT_UI, 145, 40, "Yes!", C_ACC(0), 1);
    } else {
        fb_text(&CF_FONT_UI, 145, 27, "Press some", FL_INK, 1);
        fb_text(&CF_FONT_UI, 145, 40, "keys", FL_INK, 1);
    }
    draw_chip(145, 64, "REC");
    fb_text(&CF_FONT_UI, 145, 78, "ends it", FL_INK, 1);
}
/* the colour that the screen's own parts take (cf_state.h smk_accent): what is on it. The chord's, a row's, an effect's */
static int smk_list_on(void)                     /* the list of sounds is shown (a chord is held: its name comes back sooner) */
{
    return smk_pop.until && smk_pop.list && !tour.step && (!cu_name_live || (int32_t)(smk_pop.until - cu.now) > 1300);
}
/* a job's shade: the page's colour, its hue turned a little toward the job's own colour; lifted for the dark screen */
static void smk_job_shade(uint8_t *o, const uint8_t *base, uint32_t job)
{
    uint8_t t[3];
    if (job != JOB_NONE && job < JOB_N) {
        smk_turn(t, base, smk_pal->drum[SMK_JOB_DC[job]]);
        smk_lift(o, t);
    } else {
        smk_lift(o, base);
    }
}
/* the sound editor's job-tinted palette slots (knobs SMK_JB, section strip SMK_JS) */
static void smk_edit_pal(const uint8_t *base)
{
    uint32_t k, j;
    int jb = 0, js = 0;
    uint8_t sh[3], u[3], g[3];
    for (k = 0; k < 4u; k++) {
        smk_job_shade(sh, base, cfe_job(cu.edit_part, cu.edit_sec, cu.page[SCR_EDIT], k));
        smk_mix(u, sh, SMK_K1, 70u);
        jb |= smk_lut(SMK_JB(k, 0), u);
        jb |= smk_lut(SMK_JB(k, 1), sh);
        g[0] = g[1] = g[2] = 22u;
        smk_mix(u, g, sh, 26u);
        jb |= smk_lut(SMK_JB(k, 2), u);
        g[0] = g[1] = g[2] = 34u;
        smk_mix(u, g, sh, 52u);
        jb |= smk_lut(SMK_JB(k, 3), u);
    }
    for (j = 0; j < JOB_N; j++) {
        smk_job_shade(sh, base, j);
        js |= smk_lut(SMK_JS(j, 0), sh);
        smk_mix(u, sh, SMK_K0, 170u);
        js |= smk_lut(SMK_JS(j, 1), u);
    }
    if (jb && js)
        smk_retile(SMK_JB(0, 0), 16u + JOB_N * 2u);
    else if (jb)
        smk_retile(SMK_JB(0, 0), 16u);
    else if (js)
        smk_retile(SMK_JS(0, 0), JOB_N * 2u);
}
static void smk_accent_now(void)
{
    static const uint8_t ROW[4] = {0, 4, 5, 2};  /* (as smk_palette's rows) */
    const uint8_t *c = smk_pal->kind[0];
    uint32_t r = 0;
    uint8_t o[3];
    switch (cu.scr) {
    case SCR_HOME: c = smk_fld && !smk_rd.on ? smk_pal->kind[smk_fld - 1u] : c; break;
    case SCR_SQ: r = squ.pat < SQ_NPAT ? squ.trk : 0u; break;
    case SCR_SQED: r = squ.trk; break;
    case SCR_DRUM: r = SQ_DRUMS; break;
    case SCR_BASS: r = SQ_BASS; break;
    case SCR_EDIT: c = smk_pal->drum[smk_edit_dc()]; break;   /* (a page a colour, as in GLOBE; the pads too) */
    case SCR_SAVE: r = cf_save_part() == CF_PART_BASS ? SQ_BASS : cf_save_part() == CF_PART_LAYER ? SQ_LAYER : 0u; break;
    case SCR_ENV: r = cu.env_tgt == 2u ? SQ_BASS : cu.env_tgt == 3u ? SQ_LAYER : 0u; break;
    case SCR_ARP: c = smk_pal->drum[3]; break;
    case SCR_SEQ: c = smk_pal->drum[1]; break;
    case SCR_FX: c = smk_pal->drum[SMK_FX_AT[cs.fx.order[cu.fx_pos % CFX_N] % 6u]]; break;
    case SCR_GLO: c = smk_pal->drum[(cu.page[SCR_GLO] + 1u) & 7u]; break;
    default: break;
    }
    if (r)
        c = smk_pal->drum[ROW[r & 3u]];
    if (sq_arps_open())                          /* (the knobs are the arpeggio's: its colour, as on its page) */
        c = smk_pal->drum[3];
    smk_lift(o, c);
    smk_accent(o);
    if (cu.scr == SCR_EDIT)
        smk_edit_pal(c);
}
static const char *const SMK_KIND[3] = {"FM", "VA", "REC"};
static uint32_t smk_list_n(uint32_t part) { return part < SMK_L_KIT ? cf_snd_count(part) : SQ_NKIT; }
/* the sound that the list stands at: the one that plays, or in the sequencer the one of the pattern's row */
static uint32_t smk_list_at(uint32_t part)
{
    uint32_t e, pos;
    if (part >= SMK_L_KIT) {
        e = part == SMK_L_RHY ? dm_kit(dm_cur()) : part == SMK_L_KIT ? sq_cur()->kit : sq_cur()->dkit[squ.lane % SQ_NLANE];
        for (pos = 0; pos < SQ_NKIT - 1u && SQ_KIT_ORDER[pos] != e; pos++)
            ;
        return pos;
    }
    if (cu.scr != SCR_SQ)
        return cf_snd_pos(part);
    sq_snd_want(squ.pat, part, &e, &pos);
    return cf_snd_index(part, e, pos);
}
/* the list of sounds goes with the knob, between two clicks too (a click is four counts): the small rows roll with it. The
 * large name stands still in the middle and switches there. Never more than three rows behind the knob */
static int smk_list_part(uint32_t part)          /* how far the part's knob stands from its last click, in counts */
{
    uint32_t e = cu.scr == SCR_SQ ? (smk_enc_rest[5] < smk_enc_rest[3] ? 5u : 3u) : part >= SMK_L_KIT ? 4u :
                 part == CF_PART_BASS ? (smk_bass && smk_enc_rest[3] < smk_enc_rest[2] ? 3u : 2u) : 3u;
    int c = fm1_in.enc_cnt[e];
    if ((cu.scr == SCR_HOME && smk_kbank) || smk_rd.on || (c > -2 && c < 2 && smk_enc_rest[e] >= 50u))
        return 0;                                /* (one count at rest: how the knob lies in its click, no turn) */
    return clampi(c, 1 - SMK_ENC_DIV, SMK_ENC_DIV - 1);
}
static int32_t smk_way(int32_t from, int32_t to, int32_t n)   /* the shorter way round */
{
    return ((to - from) % n + n + n / 2) % n - n / 2;
}
static void smk_list_move(uint32_t part)
{
    int32_t n = (int32_t)smk_list_n(part) * 256, at = (int32_t)smk_list_at(part) * 256, c = smk_list_part(part), to, d,
            dt = (int32_t)(cu.frame_dt < 40u ? cu.frame_dt : 40u);
    if (n <= 0)
        return;
    if (smk_lst.list != 1u + part)
        smk_lst.pos = at;
    smk_lst.list = (uint8_t)(1u + part);
    to = at + c * (256 / SMK_ENC_DIV);
    d = clampi(smk_way(smk_lst.pos, to, n), -768, 768);
    d -= d * dt / 56 + (d > 0 ? 3 : d < 0 ? -3 : 0);
    if (d > -10 && d < 10)
        d = 0;
    smk_lst.pos = ((to - d) % n + n) % n;
}
static uint32_t smk_kind_at(uint32_t part, uint32_t idx, cf_snd_t *m)   /* .. its name in m */
{
    uint32_t e, pos;
    if (part >= SMK_L_KIT) {                     /* (a kit: the X ones and the older ones in two colours) */
        str_cpy(m->name, SQ_KITS[SQ_KIT_ORDER[idx]].name, sizeof m->name);
        return SQ_KITS[SQ_KIT_ORDER[idx]].ds ? 2u : 1u;
    }
    cf_snd_at(part, idx, &e, &pos);
    cf_snd_meta(e, pos, m);
    return m->engine == ENGI_FM6 ? 0u : m->engine == ENGI_VA ? 1u : 2u;
}
/* the window, 42 px high: the number and the sound's name large, faintly on the colour of its kind, which stands at the
 * right if there is room */
static void smk_draw_sound(int y)
{
    uint32_t part = smk_pop.list - 1u, idx, k;
    int nw = fb_text_w(&CF_FONT_UI, "000", 2), nx = 14 + nw + 6, w, sc;
    cf_snd_t m;
    char b[4];
    if (!smk_list_n(part))
        return;
    idx = smk_list_at(part);
    k = smk_kind_at(part, idx, &m);
    snd_num(idx, b);
    w = fb_text_w(&CF_FONT_UI, m.name, 2);
    sc = nx + w <= 232 ? 2 : 1;
    if (sc == 1)
        w = fb_text_w(&CF_FONT_UI, m.name, 1);
    fb_rect(6, y, 228, 42, SMK_SNDB(k, 2));
    fb_rect(6, y, 4, 42, SMK_DC(SMK_KIND_DC[k]));
    fb_text(&CF_FONT_UI, 14 + nw - fb_text_w(&CF_FONT_UI, b, 2), y + 7, b, SMK_DC(SMK_KIND_DC[k]), 2);
    fb_text(&CF_FONT_UI, nx, y + (sc == 2 ? 7 : 14), m.name, FL_INK, sc);
    if (part < SMK_L_KIT && nx + w + 4 <= 228 - fb_text_w(&CF_FONT_UI, SMK_KIND[k], 1))
        fb_text_r(&CF_FONT_UI, 228, y + 2, SMK_KIND[k], SMK_DC(SMK_KIND_DC[k]), 1);
}
static void smk_draw_pop(int y)                  /* the control moved last: 44 px high */
{
    char v[24];
    int w;
    fb_signs(smk_pop.val, v, sizeof v);
    fb_rbox(6, y, 228, 44, 3, cf_panel(2));
    fb_text(&CF_FONT_UI, 14, y + 3, smk_pop.name, C_ACC(0), 1);
    w = fb_text_w(&CF_FONT_UI, v, 2);            /* (045 TAPE STRINGS just fits, from the edge) */
    fb_text(&CF_FONT_UI, w <= 212 ? 14 : w <= 226 ? 120 - w / 2 : 14, y + (w <= 226 ? 14 : 18), v, FL_INK, w <= 226 ? 2 : 1);
    if (smk_pop.bar >= 0) {
        fb_rect(120, y + 9, 106, 3, FL_BG3);
        fb_rect(120, y + 9, 106 * smk_pop.bar / 255, 3, C_ACC(1));
    }
}
/* top 17, a sound chosen on the main screen: on the whole screen under the top bar (nobody looks at the keys then): its name large, six before it and
 * six after it small, fainter the farther they are. The stripe at the
 * left and the faint band: the kind of sound. Every other band is a little lighter, and it goes with its row: so the eye can
 * follow the movement */
static void smk_draw_list(int top)               /* top 143: over the foot of a page, one row and a half on each side */
{
    uint32_t part = smk_pop.list - 1u, n;
    int f, i, half, yw = (top + 199) / 2;        /* (the window's top) */
    smk_accent_now();
    smk_list_move(part);
    n = smk_list_n(part);
    f = (int)(smk_lst.pos & 255);
    fb_rect(0, top - 1, FB_W, 241 - top, FL_BG);
    smk_draw_sound(yw);
    for (half = 0; half < 2 && n; half++) {      /* above the window, under it */
        fb_clip(0, half ? yw + 43 : top, FB_W, half ? 240 : yw - 1);
        for (i = half ? 0 : -7; i <= (half ? 8 : 0); i++) {
            int d = i * 256 - f, y = (half ? yw + 28 : yw - 1) + (d * 15 - (d < 0 ? 255 : 0)) / 256;   /* (d: rows from the middle) */
            uint32_t idx = (uint32_t)((int)(smk_lst.pos >> 8) + i + (int)n * 8) % n, k;
            cf_snd_t m;
            char b[4];
            if (half ? d <= 0 : d >= 0)
                continue;
            k = smk_kind_at(part, idx, &m);
            snd_num(idx, b);
            fb_rect(6, y, 228, 14, SMK_SNDB(k, idx & 1u));
            fb_rect(6, y, 4, 14, SMK_DC(SMK_KIND_DC[k]));
            fb_text(&CF_FONT_UI, 40 - fb_text_w(&CF_FONT_UI, b, 1), y - 1, b, SMK_DC(SMK_KIND_DC[k]), 1);
            fb_text(&CF_FONT_UI, 44, y - 1, m.name, (d < 0 ? -d : d) < 1152 ? FL_INK : FL_INK2, 1);
        }
    }
    fb_unclip();
}
static const char *smk_list_title(void) { return smk_pop.list == 1u ? "CHORD SOUNDS" : smk_pop.list == 2u ? "BASS SOUNDS" : "DRUM KITS"; }
/* what the knobs or the faders do (cf_smk.c smk_sheet), as they lie on the panel */
static void smk_draw_sheet(void)
{
    static const char *const K[2][8][2] = {
        {{"Volume", ""}, {"Scale", ""}, {"Bass", "sound"}, {"Sound", ""},
         {"Voicing", ""}, {"Glide", ""}, {"Key", ""}, {"Tempo", ""}},
        {{"Volume", ""}, {"Arp", "pattern"}, {"Arp", "speed"}, {"Arp", "octaves"},
         {"Arp", "length"}, {"Attack", ""}, {"Release", ""}, {"Drum", "kit"}}};
    static const char *const F[CFX_N + 4][2] = {
        {"Filter", ""}, {"Reverb", ""}, {"Delay", ""}, {"Distort", ""}, {"Chorus", ""}, {"Phaser", ""},
        {"Chords", "volume"}, {"Bass", "volume"}, {"Drums", "volume"}, {"free", ""}};
    uint32_t i, kn = smk_sheet.kind == 1u, n = kn ? 8u : 4u;
    char t[3] = {kn ? 'K' : 'F', 0, 0};
    for (i = 0; i < n; i++) {
        int x = 4 + (int)(i & 3u) * 59, y = 22 + (int)(i >> 2) * 39, h = kn ? 37 : 75, on = smk_sheet.hi == i + 1u;
        /* (each in the colour of what it turns, as that has it elsewhere; the one that moves is full of it) */
        static const uint8_t KC[2][8] = {{FL_INK2, SMK_DC(1), SMK_ROW(1, 0), SMK_ROW(0, 0), SMK_ROW(0, 0), SMK_ROW(0, 0), SMK_DC(1), FL_INK2},
                                         {FL_INK2, SMK_DC(3), SMK_DC(3), SMK_DC(3), SMK_DC(3), SMK_ROW(0, 0), SMK_ROW(0, 0), SMK_ROW(3, 0)}};
        uint32_t fe = smk_fx_of(i & 3u);
        uint8_t col = kn ? KC[smk_kbank & 1u][i] : fe < CFX_N ? SMK_FXC(fe) : fe == 0xF0u ? SMK_ROW(0, 0) : fe == 0xF1u ? SMK_ROW(1, 0) :
                      fe == 0xF2u ? SMK_ROW(3, 0) : FL_INK3, ink = on ? FL_BG : col;
        fb_rbox(x, y, 55, h, 3, on ? col : FL_BG2);
        t[1] = (char)('1' + i);
        uint32_t e = smk_fx_of(i & 3u);
        const char *const *w = kn ? K[smk_kbank & 1u][i] : F[e == 0xFFu ? CFX_N + 3u : e >= 0xF0u ? CFX_N + e - 0xF0u : e];
        fb_text_c(&CF_FONT_UI, x + 27, y + (kn ? 0 : 12), t, on ? FL_BG : FL_INK3, 1);
        fb_text_c(&CF_FONT_UI, x + 27, y + (kn ? w[1][0] ? 11 : 16 : 32), w[0], ink, 1);
        fb_text_c(&CF_FONT_UI, x + 27, y + (kn ? 22 : 47), w[1], ink, 1);
    }
}
/* ---- the round (cf_smkd.c): the ring of its eight steps, a step's disc in its note's colour, smaller as it fades, the
 * drums as dots inside it; beside it the control moved last; under it the pads as they lie, the special ones in the colours
 * they have on the panel */
#define RD_C(i) ((uint8_t)(64 + (i)))            /* C D E G A, MIX FAST SOUND STAY, those four dim */
static void rd_disc(int cx, int cy, int r, uint8_t c)
{
    int y, x = r;
    for (y = 0; y <= r; y++) {
        while (x * x + y * y > r * r + r)
            x--;
        fb_hline(cx - x, cy - y, 2 * x + 1, c);
        fb_hline(cx - x, cy + y, 2 * x + 1, c);
    }
}
static void rd_words(int y, const char *s, uint8_t c)   /* (beside the ring: two lines when it does not fit in one) */
{
    char b[24];
    uint32_t i, n = str_len(s), cut = 0;
    if (n > 13u)
        for (i = 1; i < 14u; i++)
            if (s[i] == ' ')
                cut = i;
    str_cpy(b, s, sizeof b);
    if (cut) {
        b[cut] = 0;
        fb_text(&CF_FONT_UI, 145, y + 14, s + cut + 1, c, 1);
    }
    fb_text(&CF_FONT_UI, 145, y, b, c, 1);
}
/* GLOBE in the round: every knob and fader as they lie, with its value; the one moved last is light */
static void rd_menu(void)
{
    uint32_t i;
    for (i = 0; i < 12u; i++) {
        int x = 3 + (int)(i & 3u) * 59, y = 19 + (int)(i >> 2) * 46, bar, on = smk_rd.hi == i + 1u && cu.now - smk_rd.hi_t < 1500u, cut = 0, k;
        char v[14], a[14];
        const char *nm = smk_rd_info(i, v, &bar);
        static const uint8_t RC[12] = {FL_INK2, RD_C(5), RD_C(1), RD_C(7), SMK_DC(0), SMK_DC(2), SMK_DC(4), RD_C(6), SMK_DC(3), FL_INK, SMK_DC(6), RD_C(1)};
        uint8_t col = RC[i], ink = on ? FL_BG : FL_INK;   /* (an effect: as on its own page; the rest: as its pad) */
        fb_rbox(x, y, 57, 43, 3, on ? col : FL_BG2);
        fb_text_c(&CF_FONT_UI, x + 29, y + 1, nm, on ? FL_BG : col, 1);
        for (k = 1; k <= 8 && v[k]; k++)         /* (a long name: two lines) */
            if (v[k] == ' ' || v[k - 1] == '-')
                cut = k;
        str_cpy(a, v, sizeof a);
        if (str_len(v) > 7u && cut) {
            a[cut] = 0;
            fb_text_c(&CF_FONT_UI, x + 29, y + 26, v + cut + (v[cut] == ' '), ink, 1);
        } else {
            a[8] = 0;
        }
        fb_text_c(&CF_FONT_UI, x + 29, y + (bar < 0 ? 14 : 16), a, ink, 1);
        if (bar >= 0) {
            fb_rect(x + 7, y + 35, 43, 3, on ? FL_INK2 : FL_BG3);
            fb_rect(x + 7, y + 35, 43 * bar / 255, 3, on ? FL_BG : col);
        }
    }
}
static void smk_draw_round(void)
{
    static const int8_t X[8] = {0, 71, 100, 71, 0, -71, -100, -71};   /* (from the top, with the clock) */
    static const int8_t H[8] = {38, 92, 92, 38, -38, -92, -92, -38};  /* (between two steps) */
    static const char *const D[4] = {"KICK", "SNR", "CLAP", "HAT"};
    uint32_t i, k;
    char b[4];
    for (i = 0; i < 9u; i++) {
        uint8_t o[3];
        smk_lut(64u + i, smk_rd_col(i, 0));
        smk_mix(o, smk_rd_col(i, 0), SMK_K0, 170u);
        if (i > 4u)
            smk_lut(68u + i, o + 0);
    }
    fb_fill(FL_BG);
    draw_topbar("", 0);
    fb_text(&CF_FONT_UI, 6, Y_TOP + 1, "Round", FL_INK2, 1);
    draw_chip(110, Y_TOP + 1, "GLOBE");
    fb_text(&CF_FONT_UI, 152, Y_TOP + 1, smk_rd.menu ? "back" : "menu", FL_INK3, 1);
    if (smk_rd.menu)
        rd_menu();
    for (i = 0; i < 8u && !smk_rd.menu; i++) {
        const rnd_step_t *s = &rnd.t[i];
        int x = 71 + X[i] * 52 / 100, y = 88 + X[(i + 6u) & 7u] * 52 / 100, at = rnd.run && rnd.i == i, r = 14;
        if (at)
            rd_disc(x, y, 17, FL_INK);
        rd_disc(x, y, 14, FL_BG3);
        if (s->n) {
            r = 7 + (int)(rnd_loud(s->wear) * 7u / 128u);
            rd_disc(x, y, r, RD_C(smk_rd_hue(s->key[0])));
            for (k = 1; k < s->n; k++)           /* (a chord: its other notes on it) */
                rd_disc(x - 9 + (int)k * 6, y, 3, RD_C(smk_rd_hue(s->key[k])));
        }
        for (k = 0; k < 4u; k++) {
            if (rnd.d[2u * i][k].vel)
                rd_disc(71 + X[i] * (32 - (int)k * 7) / 100, 88 + X[(i + 6u) & 7u] * (32 - (int)k * 7) / 100, at ? 3 : 2,
                        at ? FL_INK : SMK_DC(k));
            if (rnd.d[2u * i + 1u][k].vel)
                rd_disc(71 + H[i] * (61 - (int)k * 7) / 100, 88 + H[(i + 6u) & 7u] * (61 - (int)k * 7) / 100, 1, SMK_DC(k));
        }
    }
    if (smk_rd.menu) {
        ;
    } else if (smk_pop.until) {
        fb_text(&CF_FONT_UI, 145, 62, smk_pop.name, FL_INK2, 1);
        if (fb_text_w(&CF_FONT_UI, smk_pop.val, 2) <= 93)
            fb_text(&CF_FONT_UI, 145, 78, smk_pop.val, FL_INK, 2);
        else
            rd_words(78, smk_pop.val, FL_INK);
        if (smk_pop.bar >= 0) {
            fb_rect(145, 108, 88, 4, FL_BG3);
            fb_rect(145, 108, 88 * smk_pop.bar / 255, 4, C_ACC(1));
        }
    } else if (tour.step == TOUR_N) {
        rd_tour();
    } else {
        fb_text(&CF_FONT_UI, 145, 62, "Sound", FL_INK3, 1);
        rd_words(78, cf_snd[CF_PART_CHORD].name, FL_INK2);
    }
    if (!smk_rd.menu && rnd_count()) {           /* (there is something to keep) */
        k = (uint32_t)draw_chip(145, 126, "SEQ");
        fb_text(&CF_FONT_UI, 145 + (int)k + 4, 126, "keep it", FL_INK2, 1);
    }
    for (i = 0; i < 8u; i++) {                   /* the steps, as the left pads lie */
        const rnd_step_t *s = &rnd.t[i];
        int x = 4 + (int)(i & 3u) * 19, y = 164 + (int)(i >> 2) * 38, at = rnd.run && rnd.i == i;
        kint(b, (int)i + 1, 0);
        fb_rbox(x, y, 17, 34, 3, at ? FL_INK : s->n ? RD_C(smk_rd_hue(s->key[0])) : cf_panel(2));
        fb_text_c(&CF_FONT_UI, x + 9, y + 10, b, at || s->n ? FL_BG : FL_INK3, 1);
    }
    for (i = 0; i < 4u; i++) {
        int x = 83 + (int)i * 39, on = i == RDP_MIX ? rnd.mix : i == RDP_FAST ? rnd.fast : i == RDP_STAY ? rnd.stays : cu.now - smk_rd.snd_t < 200u;
        uint8_t c = RD_C(5u + i);
        k = cf_sn.sq_lane_t[SMK_PAD_LANE[i]];
        k = k && cf_sn.now_ms - k < 110u;
        fb_rbox(x, 164, 37, 34, 3, k ? FL_INK : SMK_DC(i));   /* (a drum: its colour, white as it sounds) */
        fb_text_c(&CF_FONT_UI, x + 19, 174, D[i], FL_BG, 1);
        fb_rbox(x, 202, 37, 34, 3, on ? c : RD_C(9u + i));   /* (a special pad: its colour, full while it is on) */
        fb_text_c(&CF_FONT_UI, x + 19, 212, SMK_RD_NAME[i], on ? FL_BG : c, 1);
    }
}
static void smk_draw_home(void)
{
    char num[5];
    int list_on;
    if (smk_rd.on) {
        smk_draw_round();
        return;
    }
    {
        static uint32_t live;
        if (cu_name_live || !cu_name[0])
            live = cu.now;
        else if (cu.now - live > 8000u)          /* (quiet: the sheet of the pads again) */
            smk_name_new = 1;
    }
    if (smk_name_new) {
        smk_name_new = 0;
        cu_name[0] = 0;
        smk_w.n = 0;
    }
    name_update();
    list_on = !(cu.pop == POP_MSG && (int32_t)(cu.now - cu.pop_until) < 0) && smk_list_on();
    fb_fill(FL_BG);
    draw_topbar(list_on ? smk_list_title() : "", 0);
    if (!list_on) {                              /* (between the buttons that choose it) */
        uint32_t part = smk_bass ? CF_PART_BASS : CF_PART_CHORD;
        int x = 6 + draw_chip(6, Y_TOP + 1, "<") + 5;
        snd_num(cf_snd_pos(part), num);          /* (its number, as on the FM-1) */
        num[3] = ' ';
        num[4] = 0;
        if (smk_bass)
            x += fb_text(&CF_FONT_UI, x, Y_TOP + 1, "BASS ", SMK_ROW(SQ_BASS, 1), 1);
        x += fb_text(&CF_FONT_UI, x, Y_TOP + 1, num, FL_INK2, 1);
        x += fb_text(&CF_FONT_UI, x, Y_TOP + 1, cf_snd[part].name, SMK_SNDC(smk_kind(part)), 1);
        draw_chip(x + 5, Y_TOP + 1, ">");
    }
    if (cf_sn.running) {                         /* the beat */
        int i;
        for (i = 0; i < cs.beats; i++)
            fb_rect(208 - (cs.beats - i) * 7, Y_TOP + 6, 5, 5,
                    i == (cf_sn.beat + cs.beats - 1) % cs.beats ? C_ACC(0) : FL_BG3);
    }
    smk_w_feed();
    if (list_on) {
        smk_draw_list(17);
        return;
    }
    smk_field(smk_sheet.kind || !cu_name[0] || cu_name_single ? SMF_NONE : cu_ch.field);
    smk_accent_now();
    fb_rect(0, 16, FB_W, 128, FLD_BG);
    if (smk_sheet.kind)
        smk_draw_sheet();
    else
        smk_draw_name();
    if (cu.pop == POP_MSG && (int32_t)(cu.now - cu.pop_until) < 0) {
        char a[64];
        int i, y = tour.step ? 69 : 98;          /* (the first steps stay under it) */
        str_cpy(a, cu.msg, sizeof a);
        for (i = 0; a[i] && a[i] != '\n'; i++)
            ;
        fb_rbox(6, y, 228, 44, 3, cf_panel(2));
        if (a[i]) {
            a[i] = 0;
            draw_chip_text_c(y + 6, a, FL_INK);
            draw_chip_text_c(y + 22, a + i + 1, FL_INK);
        } else {
            draw_chip_text_c(y + 14, a, FL_INK);
        }
    } else if (smk_pop.until && smk_pop.list && !tour.step) {
        smk_draw_state();
    } else if (smk_pop.until) {
        smk_draw_pop(tour.step ? 69 : 98);
    } else if (!tour.step) {
        smk_draw_state();
        if (!cu_name[0] && !smk_pna.on && !smk_sheet.kind)
            smk_draw_begin();
    }
    if (tour.step)
        smk_draw_tour();
    smk_draw_keys(152, 80);
    if (cu.pop == POP_SOUND_CHORD || cu.pop == POP_SOUND_BASS)
        draw_popup();
}
/* the other pages: under the picture the 37 keys small; in the sound editor what the pads pick */
static void smk_draw_strip(void)
{
    fb_rect(0, Y_KEYS, FB_W, Y_KNOBS - Y_KEYS, FL_BG);
    if (cu.scr == SCR_EDIT) {
        uint32_t i;
        for (i = 0; i < 8u; i++) {               /* the left half's pads as they lie */
            int x = 6 + (int)(i & 3u) * 38, y = Y_KEYS + (int)(i >> 2) * 17, on = i == cu.edit_sec;
            fb_rbox(x, y, 35, 15, 2, SMK_JS(cfe_sec_job(cu.edit_part, i), on ? 0 : 1));
            fb_text_c(&CF_FONT_UI, x + 17, y + 1, cfe_key_name(cu.edit_part, i), on ? FL_BG : FL_INK, 1);
        }
        for (i = 0; i < 2u; i++) {               /* .. the kick's and the snare's pads: the sound edited */
            int x = 164 + (int)i * 38, on = cu.edit_part == (i ? CF_PART_BASS : CF_PART_CHORD);
            fb_rbox(x, Y_KEYS, 35, 15, 2, SMK_ROW(i ? SQ_BASS : SQ_CHORDS, on ? 0 : 2));
            fb_text_c(&CF_FONT_UI, x + 17, Y_KEYS + 1, i ? "BASS" : "CHRD", on ? FL_BG : FL_INK, 1);
        }
        return;
    }
    name_update();
    smk_draw_keys(Y_KEYS, 32);                   /* (under them the knobs' names: cf_draw.c draw_knobs) */
}
/* the controller mode: the control moved last, its message and value; the pads and the keys that are down */
static void smk_ctl_draw(void)
{
    char b[32];
    uint32_t i, k;
    int pass;
    fb_fill(FL_BG);
    draw_topbar("", 0);
    fb_text(&CF_FONT_UI, 6, Y_TOP + 1, "Controller", C_ACC(0), 1);
    if (!pnl.last.what) {
        fb_text_c(&CF_FONT_UI, 120, 32, usb.config && !usb.suspended ? "Everything here controls" : "Connect the USB cable", FL_INK, 1);
        fb_text_c(&CF_FONT_UI, 120, 48, usb.config && !usb.suspended ? "the music software" : "to the computer", FL_INK, 1);
        fb_text_c(&CF_FONT_UI, 120, 72, "[BT] or [PATCH]: play again", FL_INK3, 1);
    } else {
        int bar = pnl.last.val;
        str_cpy(b, pnl.last.what, sizeof b);
        if (pnl.last.n) {
            if (b[1])
                str_cpy(b + str_len(b), " ", 2);
            kint(b + str_len(b), pnl.last.n, 0);
        }
        fb_text(&CF_FONT_UI, 14, 24, b, FL_INK, 2);
        str_cpy(b, pnl.last.cc == 2u ? "Pitch bend" : pnl.last.cc ? "CC " : "Note ", sizeof b);
        if (pnl.last.cc != 2u)
            kint(b + str_len(b), pnl.last.num, 0);
        str_cpy(b + str_len(b), "  channel ", 11);
        kint(b + str_len(b), pnl.last.ch + 1, 0);
        fb_text(&CF_FONT_UI, 14, 56, b, FL_INK2, 1);
        if (pnl.last.cc == 2u)
            bar = (int)pnl.last.val - 64;
        kint(b, bar, 0);
        fb_text_r(&CF_FONT_UI, 226, 24, b, C_ACC(0), 2);
        fb_rect(14, 78, 212, 5, FL_BG3);
        fb_rect(14, 78, 212 * pnl.last.val / 127, 5, C_ACC(1));
    }
    for (i = 0; i < SMK_NPAD; i++) {             /* the pads as they lie, filled by pressure */
        int x = 8 + (int)(i % 8u) * 28, y = i < 8u ? 98 : 121, on = (pnl.pads >> i) & 1u, h = on ? 3 + pnl.press[i] * 15 / 127 : 0;
        fb_rframe(x, y, 26, 20, on ? C_ACC(0) : FL_INK3);
        if (h)
            fb_rect(x + 1, y + 19 - h, 24, h, C_ACC(1));
    }
    for (pass = 0; pass < 2; pass++)
        for (k = 0; k < FM1_NKEY; k++) {
            int black = (0x54Au >> (k % 12u)) & 1u, x = smk_key_x((int)k), on = pnl.key[k] != 0;
            if (black != pass)
                continue;
            if (black) {
                fb_rect(x - 4, 152, 7, 51, FL_BG);
                fb_rect(x - 3, 152, 5, 50, on ? C_ACC(0) : FL_BG1);
            } else {
                fb_rect(x, 152, SMK_KW - 1, 80, on ? C_ACC(0) : FL_INK3);
            }
        }
    if (pnl.oct) {
        str_cpy(b, "Octave ", sizeof b);
        kint(b + 7, pnl.oct, 0);
        fb_text_r(&CF_FONT_UI, 200, Y_TOP + 1, b, FL_INK2, 1);
    }
}
