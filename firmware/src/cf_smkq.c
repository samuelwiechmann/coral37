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
/* a note's colour: that of the round and of the notes on the pads (cf_smkd.c smk_rd_col); a sharp: the note's below it */
static sq_ink_t sq_note_ink(uint32_t note)
{
    static const uint8_t C[12][2] = {{SMK_DC(0), SMK_DD(0)}, {SMK_DC(0), SMK_DD(0)}, {SMK_FC(5), SMK_DD(0)}, {SMK_FC(5), SMK_DD(0)},
                                     {SMK_DC(1), SMK_DD(1)}, {SMK_DC(5), SMK_DD(5)}, {SMK_DC(5), SMK_DD(5)}, {SMK_DC(4), SMK_DD(4)},
                                     {SMK_DC(4), SMK_DD(4)}, {SMK_DC(2), SMK_DD(2)}, {SMK_DC(2), SMK_DD(2)}, {SMK_DC(6), SMK_DD(6)}};
    sq_ink_t k = {C[note % 12u][0], C[note % 12u][1]};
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
/* a row's height: with up to four bars only the bars that play are drawn, taller */
static int sqg_rh(const sq_pat_t *p, uint32_t trk)
{
    uint32_t n = sq_tbars(p, trk);
    return n < 4u ? 34 : n == 4u ? 26 : SQG_RH;
}
static int sqg_y(const sq_pat_t *p, uint32_t trk, uint32_t b)
{
    int rh = sqg_rh(p, trk);
    return SQG_Y0 + ((int)b - (rh > SQG_RH ? (int)sq_ts(p, trk) : 0)) * rh;
}

/* the rhythm machine's page: a hit, a block w px wide or less; cx its middle, y the row's top */
static void sq_flower(int cx, int y, int w, int what, sq_ink_t k, int low)
{
    int bw = w > 11 ? 9 : w > 5 ? w - 2 : w > 2 ? w - 1 : 1;
    (void)what;
    (void)low;
    fb_rbox(cx - bw / 2, y + 2, bw, 10, bw > 4, k.ramp);
}
/* the flowers: a the colour, b its dark shade, e the eye, g green. A chord a bloom, a note of the bass a tulip, one of the
 * layer a star; three sizes, by the room that the step has */
static const char *const SQF[3][3][11] = {
    {{"...aa.aa...", "..aaabaaa..", ".aaaabaaaa.", "aaabaaabaaa", "aaaabebaaaa", ".bbbeeebbb.", "aaaabebaaaa", "aaabaaabaaa",
      ".aaaabaaaa.", "..aaabaaa..", "...aa.aa..."},
     {".aa.aa.", "aaabaaa", "aabebaa", ".beeeb.", "aabebaa", "aaabaaa", ".aa.aa."},
     {".a.a.", "aabaa", ".beb.", "aabaa", ".a.a."}},
    {{"a...a...a", "aa.aaa.aa", "aaaabaaaa", "aaababaaa", "aaababaaa", ".aaabaaa.", "..aaaaa..", "....g....", "....g...."},
     {"a..a..a", "aaabaaa", "aababaa", "aababaa", ".aabaa.", "..aaa..", "...g..."},
     {"a.a.a", "aabaa", "aabaa", ".aaa.", "..g.."}},
    {{"....a....", "...aaa...", "aa.aba.aa", ".aaabaaa.", "..abeba..", ".aaabaaa.", "aa.aba.aa", "...aaa...", "....a...."},
     {"...a...", "a.aba.a", ".aabaa.", "abbebba", ".aabaa.", "a.aba.a", "...a..."},
     {"..a..", ".aba.", "abeba", ".aba.", "..a.."}}};
#define SQF_G (sq_dim ? FL_BG3 : SMK_DC(5))      /* (its green) */
/* a flower on its stem: cx its middle, y its top, gy the ground; n: its size, 0 large .. 2 small; it sounds: white petals */
static void sq_bloom(int cx, int y, int gy, uint32_t kind, uint32_t n, sq_ink_t k, uint8_t eye, int lit)
{
    const char *const *r = SQF[kind][n];
    int w = str_len(r[0]), i, j;
    if (gy > y + w)
        fb_rect(cx, y + w, 1, gy - y - w, SQF_G);
    if (gy - y - w >= 4)                         /* (a leaf) */
        fb_rect(cx + 1, gy - 3, 2, 1, SQF_G), fb_pset(cx + 3, gy - 4, SQF_G);
    for (j = 0; j < w; j++)
        for (i = 0; i < w; i++) {
            char c = r[j][i];
            if (c != '.')
                fb_pset(cx - w / 2 + i, y + j, c == 'g' ? SQF_G : sq_dim ? (c == 'a' ? FL_BG3 : FL_BG2) : c == 'e' ? eye :
                        c == 'b' ? k.eye : lit ? FL_INK : k.ramp);
        }
}
/* a long note: a thin runner on the ground from x0 to x1 in its colour, a pair of leaves every `leaf` px, a bud at its end */
static void sq_vine(int x0, int x1, int gy, int leaf, sq_ink_t k, int ends)
{
    int x;
    uint8_t c = sq_dim ? FL_BG3 : k.ramp;
    fb_hline(x0, gy - 1, x1 - x0, c);
    for (x = x0 + leaf; x < x1 - 3; x += leaf) {
        fb_pset(x, gy - 2, c);
        fb_pset(x - 1, gy - 3, c);
        fb_pset(x + 1, gy - 3, c);
    }
    if (ends) {
        fb_pset(x1 - 1, gy - 2, c);
        fb_rect(x1 - 2, gy - 6, 3, 4, c);
    }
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
