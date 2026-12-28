/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* The sequencer's and the rhythm machine's small pictures (SMK-37). A step is a block in the colour that its pad has: a
 * drum hit in its drum's, a chord in its kind's; a note of the bass or the layer has its row's. A pattern has a colour too.
 * Included by cf_seqv.c in place of its garden. */
typedef struct { uint8_t ramp, eye; } sq_ink_t;  /* the colour, its dark shade (palette entries) */
static uint8_t sq_dim;                           /* a bar outside the window: dark */
#define SQ_C(k, s) ((s) < 2 ? (k).ramp : (k).eye)
static uint32_t smk_lane_pad(uint32_t l)         /* a drum lane: which of the eight drum pads has its colour */
{
    return l < 5u ? l : l < 8u ? 5u : l == 8u ? 6u : 7u;
}
static sq_ink_t sq_lane_ink(uint32_t l)
{
    sq_ink_t k = {(uint8_t)SMK_DC(smk_lane_pad(l)), (uint8_t)SMK_DD(smk_lane_pad(l))};
    return k;
}
static sq_ink_t sq_row_ink(uint32_t r)           /* a row: SQ_CHORDS, SQ_BASS, SQ_LAYER, SQ_DRUMS */
{
    sq_ink_t k = {(uint8_t)SMK_ROW(r & 3u, 0), (uint8_t)SMK_ROW(r & 3u, 2)};
    return k;
}
static sq_ink_t sq_pat_ink(uint32_t pi)          /* a pattern A .. H */
{
    sq_ink_t k = {(uint8_t)SMK_DC(pi & 7u), (uint8_t)SMK_DD(pi & 7u)};
    return k;
}
#define SQG_X0 12                                /* the cells: x SQG_X0 .. SQG_X1, the bars' rows SQG_RH apart */
#define SQG_X1 228
#define SQG_Y0 (Y_VIEW + 19)
#define SQG_RH 15
#define SQG_GND 13                               /* the ground: this far under a row's top */

/* a step w px wide whose middle is cx, in the row whose top is y; low: a small one (another drum than the one picked).
 * The harder it was played the taller it is (sq_tall, 0: as ever) */
static uint8_t sq_tall;
static void sq_flower(int cx, int y, int w, int what, sq_ink_t k, int low)
{
    int bw = w > 11 ? 9 : w > 5 ? w - 2 : w > 2 ? w - 1 : 1;
    (void)what;
    if (low)
        fb_rect(cx - 1, y + 9, 3, 3, sq_dim ? k.eye : k.ramp);
    else
        fb_rbox(cx - bw / 2, y + 12 - (sq_tall ? sq_tall : 10), bw, sq_tall ? sq_tall : 10, bw > 4, sq_dim ? k.eye : k.ramp);
}
/* a step that lasts: a bar from its start to its end */
static void sq_runner(int x0, int x1, int gy, const int *cx, int n, sq_ink_t k, int ends)
{
    (void)cx;
    (void)n;
    (void)ends;
    if (x1 > x0)
        fb_rect(x0, gy - 9, x1 - x0, 6, sq_dim ? k.eye : k.ramp);
}
static void sq_firefly(int x, int y) { fb_rect(x, y, 3, 3, FL_INK); }   /* (what plays) */
/* the cat that walks where the time is: x its middle, y the ground under its feet; a step every eighth of a beat or so */
static void smk_cat(int x, int y)
{
    static const uint16_t C[2][8] = {{0x805, 0x407, 0x40D, 0x3FF, 0x3FE, 0x1FC, 0x294, 0x492},   /* (12 px wide, the left one first) */
                                     {0x405, 0x807, 0x80D, 0x7FF, 0x3FE, 0x1FC, 0x098, 0x098}};
    uint32_t f = cf_sn.sq_t / 12u & 1u;
    int i, j, p;
    for (p = 0; p < 2; p++)                      /* (a dark edge first: it walks over the notes) */
        for (j = 0; j < 8; j++)
            for (i = 0; i < 12; i++)
                if (C[f][j] >> (11 - i) & 1u) {
                    if (p)
                        fb_pset(x - 6 + i, y - 8 + j, FL_INK);
                    else
                        fb_rect(x - 7 + i, y - 9 + j, 3, 3, FL_BG);
                }
}
/* a track's sign, 11 x 11: three notes, a low one, a line of them, four drums */
static void sq_track_icon(int x, int y, uint32_t trk, sq_ink_t k)
{
    static const uint8_t R[4][4][4] = {{{0, 1, 9, 2}, {0, 5, 9, 2}, {0, 9, 9, 2}, {0, 0, 0, 0}},
                                       {{0, 8, 10, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
                                       {{0, 7, 3, 2}, {4, 4, 3, 2}, {8, 1, 3, 2}, {0, 0, 0, 0}},
                                       {{0, 0, 5, 5}, {6, 0, 5, 5}, {0, 6, 5, 5}, {6, 6, 5, 5}}};
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        const uint8_t *r = R[trk & 3u][i];
        if (r[2])
            fb_rect(x + r[0], y + r[1], r[2], r[3], trk == SQ_DRUMS ? SMK_DC(i) : k.ramp);   /* (trk | 4: all in k) */
    }
}
