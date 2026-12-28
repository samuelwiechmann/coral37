/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* Written down: the notes and chords played last, on a treble and a bass staff at the left of the name. Included by cf_smkv.c.
 *
 * A column: what was struck together (within SMK_WT ms). A known chord: all its notes, in the colour of its kind; single
 * notes: the new ones, each in the colour that its key has in the scale. Five columns, the oldest leaves (sooner when
 * the others have signs or notes side by side). A note is a place
 * on the staff (0: the C 5 octaves under middle C's, 35: middle C) and its sign, spelled as in the name. The keys' octave
 * (OCT) is left out, as on the small keys.
 * Its length counts in beats of the tempo and grows while it sounds: eighth, quarter, half, whole (from 0.6, 1.4, 2.8). */
#define SMK_WX 4                                 /* the box: x, y, its size */
#define SMK_WY 18
#define SMK_WW 112
#define SMK_WH 106
#define SMK_WC 77                                /* middle C; 4 px a step, 8 between two lines */
#define SMK_WN 5u
#define SMK_WT 70u
#define SMK_WY_AT(st) (SMK_WC - ((st) - 35) * 4)
typedef struct { uint8_t n, len, st[8], s[8], nt[8]; } smk_col8_t;   /* len: 0 eighth .. 3 whole, 0x80 it still sounds; s: the sign + 2, over it (<< 3) the colour, SMF_* */
static struct {
    smk_col8_t c[SMK_WN];
    uint8_t n;
    uint32_t at[SMK_WN], live[4], base[4];       /* when each column began; the notes that sound; those before the last column */
} smk_w;

static void smk_w_feed(void)
{
    const uint8_t *nt = cf_sn.out.sounding && cf_sn.out.n ? cf_sn.out.note : cf_sn.sq_dnote;
    uint32_t i, cnt = cf_sn.out.sounding && cf_sn.out.n ? cf_sn.out.n : cf_sn.sq_dn, now[4] = {0, 0, 0, 0}, fresh = 0, had = 0;
    smk_col8_t *c;
    int lo = 99, hi = 0, d = 0;
    if (cu_name_live)
        for (i = 0; i < cnt; i++)
            now[nt[i] >> 5 & 3u] |= 1u << (nt[i] & 31u);
    for (i = 0; i < 4u; i++) {
        fresh |= now[i] & ~smk_w.live[i];
        had |= smk_w.live[i];
    }
    if (fresh) {
        if (!smk_w.n || !had || cu.now - smk_w.at[smk_w.n - 1u] >= SMK_WT) {
            if (smk_w.n == SMK_WN)
                for (i = 1; i < SMK_WN; i++) {
                    smk_w.c[i - 1u] = smk_w.c[i];
                    smk_w.at[i - 1u] = smk_w.at[i];
                }
            else
                smk_w.n++;
            smk_w.at[smk_w.n - 1u] = cu.now;
            for (i = 0; i < 4u; i++)
                smk_w.base[i] = smk_w.live[i];
        }
        c = &smk_w.c[smk_w.n - 1u];
        c->n = 0;
        c->len = 0x80u;
        for (i = 0; i < 128u && c->n < 8u; i++) {
            char a[4];
            uint32_t col;
            int sg, st;
            if (!(now[i >> 5] >> (i & 31u) & 1u) || (cu_name_single && smk_w.base[i >> 5] >> (i & 31u) & 1u))
                continue;
            if (cu_name_single) {
                static const uint8_t K[6] = {SMF_NONE, SMF_MAJ, SMF_MIN, SMF_DIM, SMF_NONE, SMF_NONE};
                cf_pc_name((int)(i % 12u), &cu_spell, a);
                col = K[smk_key_tint((int)(i % 12u))];
            } else {
                smk_ch_note(&cu_ch, cu_sp(), i % 12u, a);
                col = cu_ch.field;
            }
            sg = a[1] == '#' ? (a[2] ? 2 : 1) : a[1] == 'b' ? (a[2] ? -2 : -1) : 0;
            st = ((int)i - sg) / 12 * 7 + (a[0] - 'A' + 5) % 7 - 7 * cs.chord.octave;
            st = st < 0 ? 0 : st;
            lo = st < lo ? st : lo;
            hi = st > hi ? st : hi;
            c->st[c->n] = (uint8_t)st;
            c->nt[c->n] = (uint8_t)i;
            c->s[c->n++] = (uint8_t)((uint32_t)(sg + 2) | col << 3);
        }
        while (hi + d > 49)                      /* (beyond the 37 keys: in the next octave that has room) */
            d -= 7;
        while (lo + d < 24)
            d += 7;
        for (i = 0; i < c->n; i++)
            c->st[i] = (uint8_t)(c->st[i] + d);
    }
    for (i = 0; i < smk_w.n; i++) {              /* the ones that sound grow */
        uint32_t k, on = 0, t = (cu.now - smk_w.at[i]) * cs.bpm / 6000u;   /* (tenths of a beat) */
        c = &smk_w.c[i];
        if (!(c->len & 0x80u))
            continue;
        for (k = 0; k < c->n; k++)
            on |= now[c->nt[k] >> 5 & 3u] >> (c->nt[k] & 31u) & 1u;
        c->len = (uint8_t)((t >= 28u ? 3u : t >= 14u ? 2u : t >= 6u) | (on ? 0x80u : 0u));
    }
    for (i = 0; i < 4u; i++)
        smk_w.live[i] = now[i];
}

static void smk_w_bits(int x, int y, const uint16_t *b, int n, uint8_t c)   /* n rows of 16, the left one in bit 15 */
{
    int i, k;
    for (i = 0; i < n; i++)
        for (k = 0; k < 16; k++)
            if (b[i] >> (15 - k) & 1)
                fb_pset(x + k, y + i, c);
}
static void smk_w_draw(void)
{
    static const uint16_t TREBLE[53] = {
        0x0070, 0x0058, 0x00C8, 0x00CC, 0x008C, 0x018C, 0x018C, 0x018E, 0x018E, 0x018C, 0x018C, 0x018C, 0x019C, 0x0198, 0x00B8, 0x00F8, 0x00F0, 0x00E0,
        0x01E0, 0x03C0, 0x03C0, 0x07C0, 0x0F40, 0x1E60, 0x3C60, 0x7860, 0x7020, 0xF1F0, 0xE3F8, 0xE7FC, 0xEE3E, 0xCC37, 0xCC17, 0xCC13, 0xC613, 0xC39F,
        0xE1FE, 0xE01E, 0x701C, 0x3E38, 0x0FF8, 0x0008, 0x0008, 0x000C, 0x000C, 0x000C, 0x000C, 0x0708, 0x0F08, 0x0F18, 0x0730, 0x03E0, 0x00C0};
    static const uint16_t BASS[26] = {
        0x0FC0, 0x1FE0, 0x3070, 0x3073, 0x603B, 0x6038, 0x7038, 0x7818, 0x7818, 0x7838, 0x0038, 0x003B, 0x003B, 0x0070, 0x0070, 0x0060, 0x00E0, 0x01C0,
        0x0180, 0x0380, 0x0700, 0x0E00, 0x1C00, 0x3800, 0xE000, 0x8000};
    static const uint16_t SIGN[5][9] = {{0xA000, 0xA000, 0xA000, 0xF000, 0xF000, 0xF000, 0xF000, 0xA000, 0}, {0x8000, 0x8000, 0x8000, 0xE000, 0x9000, 0x9000, 0xA000, 0xC000, 0}, {0},
                                        {0x5000, 0x5000, 0xF800, 0x5000, 0x5000, 0xF800, 0x5000, 0x5000, 0}, {0, 0, 0x8800, 0x5000, 0x2000, 0x5000, 0x8800, 0, 0}};
    static const uint16_t HEAD[3][7] = {{0x0E00, 0x3F00, 0x7F00, 0xFF00, 0xFE00, 0xFC00, 0x7000}, {0x0E00, 0x3300, 0x6100, 0xC300, 0x8600, 0xCC00, 0x7000},
                                        {0x3C00, 0x6600, 0xC300, 0xC300, 0xC300, 0x6600, 0x3C00}};
    static const uint16_t FLAG[2][9] = {{0x8000, 0xC000, 0x6000, 0x3000, 0x1000, 0x1000, 0x1000, 0x2000, 0}, {0, 0x2000, 0x1000, 0x1000, 0x1000, 0x3000, 0x6000, 0xC000, 0x8000}};
    uint32_t i, k;
    int s, w[SMK_WN], x0 = SMK_WX + 24;
    fb_rbox(SMK_WX, SMK_WY, SMK_WW, SMK_WH, 2, FLD_CARD);
    for (s = 25; s <= 45; s += 2)
        if (s != 35)
            fb_hline(SMK_WX + 3, SMK_WY_AT(s), SMK_WW - 6, FLD_LINE);
    smk_w_bits(SMK_WX + 4, 28, TREBLE, 53, FLD_CLEF);
    smk_w_bits(SMK_WX + 4, 85, BASS, 26, FLD_CLEF);
    for (i = smk_w.n, s = 0; i; i--) {           /* how wide each is, from the last one back; those that fit */
        const smk_col8_t *c = &smk_w.c[i - 1u];
        int sg = 0, two = 0;
        for (k = 0; k < c->n; k++) {
            sg |= (c->s[k] & 7u) != 2u;
            two |= k && c->st[k] - c->st[k - 1u] < 2;
        }
        w[i - 1u] = sg;
        s += 14 + sg * 6 + two * 7;
        if (s > SMK_WW - 26 && i < smk_w.n)
            break;
    }
    for (; i < smk_w.n; i++) {
        const smk_col8_t *c = &smk_w.c[i];
        int x = x0 + 2 + w[i] * 6, wide = 0, last = -9, side = 0, up = 0, y0 = 0, y1 = 0;
        uint32_t len = c->len & 3u;
        uint8_t ink = FL_INK;
        for (k = 0; k < c->n; k++) {
            int st = c->st[k], y = SMK_WY_AT(st);
            uint32_t col = c->s[k] >> 3, sg = c->s[k] & 7u;
            ink = col ? SMK_FL(col) : FL_INK;
            up += (st < 35 ? 29 : 41) - st;
            y0 = k ? y0 : y;                     /* (the lowest, the highest) */
            y1 = y;
            side = st - last < 2 && !side;       /* (beside its neighbour) */
            last = st;
            wide |= side;
            for (s = 47; s <= st; s += 2)
                fb_hline(x - 2, SMK_WY_AT(s), 12 + side * 7, FLD_CLEF);
            if (st == 35)
                fb_hline(x - 2, y, 12 + side * 7, FLD_CLEF);
            smk_w_bits(x + side * 7, y - 3, HEAD[len < 2u ? 0u : len - 1u], 7, ink);
            if (sg != 2u)
                smk_w_bits(x - (sg == 3u ? 6 : sg == 4u ? 6 : 5), y - (sg == 1u || !sg ? 6 : 4), SIGN[sg], 9, ink);
        }
        if (len < 3u && c->n) {                  /* the stem: away from the staff's edge; the eighth's flag */
            int a = up > 0 ? clampi(y1 - 22, SMK_WY + 2, 200) : y1 + 1, b = up > 0 ? y0 - 1 : clampi(y0 + 22, 0, SMK_WY + SMK_WH - 3);
            fb_vline(x + (up > 0 ? 7 : 0), a, b - a + 1, ink);
            if (!len)
                smk_w_bits(x + (up > 0 ? 8 : 1), up > 0 ? a : b - 8, FLAG[up <= 0], 9, ink);
        }
        x0 = x + 12 + wide * 7;
    }
}
