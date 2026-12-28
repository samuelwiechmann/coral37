/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* The sequencer's Drums page on the SMK-37: one bar, all eight drums, a line and a colour for each. Included by cf_seqv.c. */
/* Drum pattern page: one bar of eight drum lines. */

static const char sqd_names[8][5] = {
    "KICK", "SNR", "CLAP", "HAT", "OPEN", "TOM", "RIM", "BELL"
};

/* Left x of step i inside the grid (x 42 to 236). */
static int sqd_cx(int i, int st)
{
    return 42 + i * 194 / st;
}

/* Draw a 5x5, 7x7 or 9x9 daisy centred at (cx, cy). */
static void sqd_daisy(int cx, int cy, int sz, uint8_t col)
{
    static const uint16_t mask[12] = {
        /* Soft 5 x 5: dy = 0..2 */
        0x01Fu, 0x00Eu, 0x004u,
        /* Middle 7 x 7: dy = 0..3 */
        0x07Fu, 0x01Cu, 0x02Au, 0x008u,
        /* Loud 9 x 9: dy = 0..4 */
        0x1FFu, 0x07Cu, 0x0FEu, 0x054u, 0x010u
    };
    static const uint8_t off[3] = { 0u, 3u, 7u };
    int r = sz + 2;
    int w = 2 * r + 1;
    int dy, dx;

    for (dy = 0; dy <= r; dy++) {
        uint16_t bits = mask[off[sz] + (uint8_t)dy];
        for (dx = 0; dx < w; dx++) {
            if ((bits & (1u << dx)) != 0u) {
                int px = cx - r + dx;
                if (px >= 0 && px < 240) {
                    fb_pset(px, cy - dy, col);
                    if (dy != 0) {
                        fb_pset(px, cy + dy, col);
                    }
                }
            }
        }
    }
    if (cx >= 0 && cx < 240) {
        fb_pset(cx, cy, FL_INK);
    }
    if (sz == 2 && cx > 0 && cx < 239) {
        fb_hline(cx - 1, cy, 3, FL_INK);
        fb_pset(cx, cy - 1, FL_INK);
        fb_pset(cx, cy + 1, FL_INK);
    }
}

/* Draw all hits of one lane for the shown bar. */
static void sqd_draw_lane(const sq_pat_t *p, uint32_t lane, uint32_t bar,
    int st, int play_step)
{
    uint32_t pad = smk_lane_pad(lane);
    uint32_t row = p->hit[lane][bar];
    uint8_t base = sq_lane_ink(lane).ramp;
    int top, cy, s;

    if (pad >= 8u) {
        return;
    }
    top = 35 + 13 * (int)pad;
    cy = top + 6;
    for (s = 0; s < st; s++) {
        int x0, cw, cx, sz;
        uint32_t v;
        uint8_t col;

        if (!sq_hit(row, s)) {
            continue;
        }
        x0 = sqd_cx(s, st);
        cw = sqd_cx(s + 1, st) - x0;
        cx = x0 + cw / 2;
        if ((s & 1) != 0) {
            cx += (int)p->swing * cw / 200;
        }
        v = sq_hit_vel(row, (uint32_t)s);
        sz = (v == SQV_SOFT) ? 0 : (v == SQV_LOUD) ? 2 : 1;
        col = (s == play_step) ? FL_INK : base;
        if (cw < 9) {
            int bw = cw - 2;
            int bh = 4 + sz * 3;
            int bx = cx - bw / 2;
            int by = top + (13 - bh) / 2;
            if (bw < 1) {
                bw = 1;
            }
            if (bx < 0) {
                bw += bx;
                bx = 0;
            }
            if (bx + bw > 240) {
                bw = 240 - bx;
            }
            if (bw > 0) {
                fb_rbox(bx, by, bw, bh, 1, col);
            }
        } else {
            sqd_daisy(cx, cy, sz, col);
        }
    }
}

/* Draw one bar of the drum pattern. */
static void draw_sq_drums(const sq_pat_t *p)
{
    uint8_t pad_col[8];
    uint32_t used[8];
    uint32_t bar = squ.bar;
    uint32_t sel_pad = smk_lane_pad(squ.lane);
    uint32_t l;
    int st = (int)sq_dsteps();
    int beats = (int)cs.beats;
    int sel_y, i, s;
    int playing = 0;
    int play_x = 0;
    int play_step = -1;

    if (st < 1) {
        return;
    }
    if (beats < 1) {
        beats = 1;
    }
    if (sel_pad >= 8u) {
        sel_pad = 0u;
    }
    sel_y = 35 + 13 * (int)sel_pad;

    /* Find each line's colour and which steps have a hit. */
    for (i = 0; i < 8; i++) {
        pad_col[i] = FL_INK;
        used[i] = 0u;
    }
    for (l = SQ_NLANE; l-- > 0u; ) {
        uint32_t pad = smk_lane_pad(l);
        if (pad < 8u) {
            uint32_t row = p->hit[l][bar];
            pad_col[pad] = sq_lane_ink(l).ramp;
            for (s = 0; s < st && s < 32; s++) {
                if (sq_hit(row, s)) {
                    used[pad] |= 1u << s;
                }
            }
        }
    }
    pad_col[sel_pad] = sq_lane_ink(squ.lane).ramp;

    /* Highlight the picked line and every second beat column. */
    fb_rect(38, sel_y, 202, 13, FL_BG2);
    for (s = 0; s < st; s++) {
        if (((s * beats / st) & 1) != 0) {
            int x0 = sqd_cx(s, st);
            int cw = sqd_cx(s + 1, st) - x0;
            fb_rect(x0, 35, cw, 104, FL_BG2);
            fb_rect(x0, sel_y, cw, 13, FL_BG3);
        }
    }

    /* Draw the eight drum names on the left. */
    for (i = 0; i < 8; i++) {
        int y = 35 + 13 * i;
        if ((uint32_t)i == sel_pad) {
            int tw = fb_text_w(&CF_FONT_UI, sqd_names[i], 1);
            fb_rbox(2, y + 1, tw + 4, 11, 2, pad_col[i]);
            fb_text(&CF_FONT_UI, 4, y, sqd_names[i], FL_BG, 1);
        } else {
            fb_text(&CF_FONT_UI, 4, y, sqd_names[i], pad_col[i], 1);
        }
    }

    /* Draw dots on empty steps. */
    for (s = 0; s < st; s++) {
        int x0 = sqd_cx(s, st);
        int x1 = sqd_cx(s + 1, st);
        int mx = (x0 + x1) / 2 - 1;
        uint8_t dc = ((s * beats) % st == 0) ? FL_INK3 : FL_BG3;
        for (i = 0; i < 8; i++) {
            if (s < 32 && (used[i] & (1u << s)) != 0u) {
                continue;
            }
            fb_rect(mx, 35 + 13 * i + 5, 2, 2, dc);
        }
    }

    /* Draw the playhead line under the daisies while this bar plays. */
    if (sq_playing_here() && sq_trk_bar(p, SQ_DRUMS, cf_sn.sq_n) == bar &&
        cf_sn.sq_bt > 0) {
        uint32_t t = cf_sn.sq_t;
        uint32_t bt = cf_sn.sq_bt;
        uint32_t u;
        while (bt > 65535u) {
            t >>= 1;
            bt >>= 1;
        }
        if (t >= bt) {
            t = bt - 1u;
        }
        play_x = 42 + (int)(t * 194u / bt);
        u = t * (uint32_t)st * 200u / bt;
        play_step = (int)(u / 200u);
        if ((play_step & 1) != 0 && (int)(u % 200u) < (int)p->swing) {
            play_step--;
        }
        playing = 1;
        fb_rect(play_x, 35, 1, 104, FL_INK2);
    }

    /* Draw hits, with the picked lane last so it stays on top. */
    for (l = 0; l < SQ_NLANE; l++) {
        if (l != squ.lane) {
            sqd_draw_lane(p, l, bar, st, play_step);
        }
    }
    if (squ.lane < SQ_NLANE) {
        sqd_draw_lane(p, squ.lane, bar, st, play_step);
    }

    /* Draw the selection frame around the picked step. */
    if (!squ.nofr) {
        int step = (int)squ.step;
        if (step >= 0 && step < st) {
            int x0 = sqd_cx(step, st);
            fb_rframe(x0, sel_y, sqd_cx(step + 1, st) - x0, 13, FL_INK);
        }
    }

    /* Draw the cat walking along the picked line while this bar plays. */
    if (playing) {
        int cat_x = play_x - 6;
        if (cat_x > 228) {
            cat_x = 228;
        }
        smk_cat(cat_x, sel_y + 12);
    }
}
