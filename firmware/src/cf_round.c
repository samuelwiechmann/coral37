/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* The round (SMK-37, SEQ REC on the main screen): eight steps that go round and round, after the Dato DUO. The first
 * press starts it; a press goes to the step nearest in time and is heard at once; every key lands on C D E G A; keys
 * pressed together are a chord of three at most. All of it stays (rnd.stays, on at the start). Switched off, what
 * nobody touches gets quieter and goes, the more there is the sooner: one sound alone is loud for fifteen rounds, with
 * thirteen or more it is three. Nothing left: it stops. The rules were tried on a web page first.
 * The clock and the notes are the audio side's; the panel sets the bytes marked volatile, its presses come as events
 * (CFE_ROUND). Included by cf_out.c after cf_drum.c. */
#define RND_N 8u
#define RND_LOUD 3072u                           /* a sound's wear up to which it is loud; and where it is gone */
#define RND_GONE 4096u
#define RND_NOFF 16u
#ifndef SMK_LATE
#define SMK_LATE 0u                              /* (the browser build, tools/emu/web/smk_desk.c: samples the player hears the
                                                  * music late. A press goes that much back, but not the one that starts it) */
#endif
static const uint8_t RND_LANE[4] = {DM_K, DM_S, DM_C, DM_H};
typedef struct { uint8_t n, key[3], vel; uint16_t born, skip, wear; } rnd_step_t;   /* wear: rnd.wear when it was new */
typedef struct { uint8_t vel; uint16_t born, skip, wear; } rnd_hit_t;   /* (vel 0: none) */
static struct {
    volatile uint8_t stays, fast, mix, lev, kit; /* the sounds stay; double speed; mixed steps; the drums 0..100 %; kit */
    volatile uint8_t arp, dsix;                  /* a step's notes one after the other (rnd_arp); drums on 16 steps */
    volatile uint16_t bpm, ms;                   /* two steps a beat; how long a note sounds */
    uint8_t on, run, was, i, pi, nx, mid;        /* mode; goes round; stays before; step now, before, next; half done */
    uint16_t n, wear;                            /* steps since the start; how much all have worn since then */
    uint32_t pos, plen, seed;                    /* samples since this step began; the step before's length */
    rnd_step_t t[RND_N];
    rnd_hit_t d[2u * RND_N][4];
    uint8_t an, ag;                              /* the arpeggio in this step: its notes sounded so far, 0 none; loud */
    struct { uint8_t note; uint32_t left; } off[RND_NOFF];   /* the notes sounding: samples left, 0 none */
} rnd = {.lev = 100, .bpm = 100, .ms = 360};

static uint32_t rnd_rand(void)                   /* 0..7 */
{
    rnd.seed = rnd.seed * 1664525u + 1013904223u;
    return rnd.seed >> 29;
}
static uint32_t rnd_len(void) { return (FS * 30u / (rnd.bpm ? rnd.bpm : 100u)) >> (rnd.fast != 0); }
static uint32_t rnd_loud(uint32_t wear)          /* 0..128 */
{
    uint32_t a = (uint16_t)(rnd.wear - wear);
    return rnd.stays || a < RND_LOUD ? 128u : a >= RND_GONE ? 0u : 128u - (a - 2816u) / 10u;
}
static uint32_t rnd_count(void)                  /* the sounds in it (at most 13: rnd_tick's rule) */
{
    uint32_t i, k, c = 0;
    for (i = 0; i < RND_N && c < 13u; i++)
        c += rnd.t[i].n != 0;
    for (i = 0; i < 2u * RND_N && c < 13u; i++)
        for (k = 0; k < 4u && c < 13u; k++)
            c += rnd.d[i][k].vel != 0;
    return c;
}
static void rnd_quiet(void)
{
    uint32_t k;
    for (k = 0; k < RND_NOFF; k++)
        if (rnd.off[k].left) {
            rnd.off[k].left = 0;
            cfp_off(0, rnd.off[k].note);
        }
}
static void rnd_clear(void)
{
    rnd_quiet();
    memset(rnd.t, 0, sizeof rnd.t);
    memset(rnd.d, 0, sizeof rnd.d);
    rnd.run = 0;
}
static void rnd_mode(int on)
{
    rnd_clear();
    rnd.on = cfx_rnd = (uint8_t)on;
    rnd.fast = rnd.mix = rnd.arp = rnd.an = rnd.mid = 0;
    rnd.stays = rnd.was = 1;
}
static void rnd_note(uint32_t note, uint32_t vel)
{
    uint32_t k, b = 0;
    for (k = 0; k < RND_NOFF; k++) {
        if (rnd.off[k].left && rnd.off[k].note == note) {   /* (struck again) */
            b = k;
            break;
        }
        if (rnd.off[k].left < rnd.off[b].left)
            b = k;
    }
    if (rnd.off[b].left)
        cfp_off(0, rnd.off[b].note);
    rnd.off[b].note = (uint8_t)note;
    rnd.off[b].left = rnd.ms * (FS / 1000u) + 1u;
    cfp_on(0, note, vel ? vel : 1u);
}
static void rnd_hit(uint32_t d, uint32_t vel) { dmp_hand(RND_LANE[d & 3u], vel, rnd.kit, rnd.lev); }

static void rnd_start(uint32_t i, uint32_t age)
{
    rnd.run = 1;
    rnd.n = 0;
    rnd.i = rnd.pi = (uint8_t)i;
    rnd.nx = (uint8_t)(rnd.mix ? rnd_rand() : (i + 1u) % RND_N);
    rnd.pos = age;
    rnd.plen = 0;
    rnd.mid = 0;
}
/* the step a press belongs to, age samples ago: the nearest, before or after; its count to *n */
static uint32_t rnd_near(uint32_t age, uint16_t *n)
{
    int32_t t;
    if (!rnd.run)
        rnd_start(0, age > SMK_LATE ? age - SMK_LATE : 0u);
    t = (int32_t)rnd.pos - (int32_t)age;
    *n = rnd.n;
    if (2 * t >= (int32_t)rnd_len()) {
        *n = (uint16_t)(rnd.n + 1u);
        return rnd.nx;
    }
    if (rnd.plen && t < 0 && -2 * t > (int32_t)rnd.plen) {
        *n = (uint16_t)(rnd.n - 1u);
        return rnd.pi;
    }
    return rnd.i;
}
static const uint8_t RND_LAND[12] = {0, 0, 2, 4, 4, 4, 7, 7, 7, 9, 9, 12};   /* (where each key lands: also on the keys' picture, cf_smkv.c) */
static void rnd_key(uint32_t k, uint32_t vel, uint32_t age)
{
    uint16_t n;
    rnd_step_t *s = &rnd.t[rnd_near(age, &n)];
    uint32_t j;
    k = k - k % 12u + RND_LAND[k % 12u];
    for (j = 0; j < s->n && s->born == n; j++)
        if (s->key[j] == k)
            break;
    if (s->n && s->born == n && j < s->n)        /* (two keys on one note) */
        return;
    rnd_note(k, vel);
    if (s->n && s->born == n) {                  /* pressed together: a chord (a fourth is only heard) */
        if (s->n < 3u)
            s->key[s->n++] = (uint8_t)k;
        return;
    }
    s->n = 1;
    s->key[0] = (uint8_t)k;
    s->vel = (uint8_t)vel;
    s->born = s->skip = n;
    s->wear = rnd.wear;
}
/* the drum slot (0..15) a press belongs to, age samples ago; its half-step count to *hn */
static uint32_t rnd_dnear(uint32_t age, uint16_t *hn)
{
    int32_t t, len;
    if (!rnd.dsix) {
        uint16_t n;
        uint32_t at = rnd_near(age, &n);
        *hn = (uint16_t)(n * 2u);
        return at * 2u;
    }
    if (!rnd.run)
        rnd_start(0, age > SMK_LATE ? age - SMK_LATE : 0u);
    t = (int32_t)rnd.pos - (int32_t)age;
    len = (int32_t)rnd_len();
    if (4 * t >= 3 * len) {
        *hn = (uint16_t)(rnd.n * 2u + 2u);
        return rnd.nx * 2u;
    }
    if (4 * t >= len) {
        *hn = (uint16_t)(rnd.n * 2u + 1u);
        return rnd.i * 2u + 1u;
    }
    if (rnd.plen && t < 0 && -4 * t > 3 * (int32_t)rnd.plen) {
        *hn = (uint16_t)(rnd.n * 2u - 2u);
        return rnd.pi * 2u;
    }
    if (rnd.plen && t < 0 && -4 * t > (int32_t)rnd.plen) {
        *hn = (uint16_t)(rnd.n * 2u - 1u);
        return rnd.pi * 2u + 1u;
    }
    *hn = (uint16_t)(rnd.n * 2u);
    return rnd.i * 2u;
}
static void rnd_drum(uint32_t d, uint32_t vel)
{
    uint16_t hn;
    rnd_hit_t *h = &rnd.d[rnd_dnear(SMK_LATE, &hn)][d & 3u];
    rnd_hit(d, vel);
    h->vel = (uint8_t)(vel ? vel : 1u);
    h->born = h->skip = hn;
    h->wear = rnd.wear;
}
/* a step's pad: a full one goes, an empty one gets a surprise */
static void rnd_pad(uint32_t i, uint32_t vel)
{
    static const uint8_t UP[8] = {0, 2, 4, 7, 9, 12, 14, 16};
    rnd_step_t *s = &rnd.t[i % RND_N];
    uint16_t n;
    uint32_t at;
    if (s->n) {
        s->n = 0;
        return;
    }
    if (!rnd.run)
        rnd_start(i % RND_N, 0);
    at = rnd_near(0, &n);
    s->key[0] = (uint8_t)(60u + UP[rnd_rand()]);
    s->vel = (uint8_t)vel;
    s->n = 1;
    s->born = n;
    s->wear = rnd.wear;
    s->skip = (uint16_t)(at == i % RND_N ? n : rnd.n);
    rnd_note(s->key[0], vel);
}
/* the round was kept (cf_smkd.c smk_rd_keep): pattern pat, which is this round, goes on from the step it is on, its
 * place in that step too; what has sounded already is not struck again (as cf_drum.c dmp_take_over) */
static void rnd_over(uint32_t pat)
{
    uint32_t len = rnd_len(), t = rnd.run ? (rnd.i * len + (rnd.pos < len ? rnd.pos : len - 1u)) / (len * RND_N / 384u) : 0u, i;
    int run = rnd.run;
    rnd_mode(0);
    sqp_setup(pat, 0);
    cfm_restart();
    cfm.running = 1;
    if (run) {
        sqp.t = t < 384u ? t : 383u;             /* (a bar of four beats: 384 ticks) */
        while (sqp.nu < SQ_U && sqp.nu * sqp_bar_ticks() / SQ_U <= sqp.t)
            sqp.nu++;
        while (sqp.nh < sq_dsteps() && sqp_drum_tick(&sq_st.pat[pat % SQ_NPAT], sqp.nh) <= sqp.t)
            sqp.nh++;
        i = sqp.t / SQ_PPQN;                     /* (the beat with it) */
        cfm.beat = (uint8_t)((i + 1u) % 4u);
        cfm.beats_done = i + 1u;
        cfm.acc = sqp.t % SQ_PPQN * (FS * 60u / SQ_PPQN);
    }
    sqp_now();
}
static void rnd_event(uint32_t a, uint32_t b, uint32_t v)
{
    if (a < 2u) {                                /* the mode off, on */
        rnd.seed ^= v + cf_now_ms * 2654435761u;
        rnd_mode((int)a);
    } else if (!rnd.on) {
        return;
    } else if (a == 2u) {                        /* a key: note b, its velocity, its age in ms */
        rnd_key(b, v & 127u, (v >> 7) * (FS / 1000u) + SMK_LATE);
    } else if (a == 3u) {
        rnd_drum(b, v);
    } else if (a == 4u) {
        rnd_pad(b, v);
    } else if (a == 6u) {
        rnd_over(b);
    } else {
        rnd_clear();
    }
}
/* ARP: a step's notes in turn, two of them (one alone: with its octave) or four (a chord of three: up and back) */
static void rnd_arp(void)
{
    const rnd_step_t *s = &rnd.t[rnd.i];
    uint32_t m = s->n == 3u ? 4u : 2u, k = rnd.an, j;
    uint8_t v[3];
    if (!k || !s->n || k >= m || rnd.pos < rnd_len() * k / m)
        return;
    for (j = 0; j < s->n; j++) {                 /* (low to high) */
        uint32_t i = j;
        for (; i && v[i - 1u] > s->key[j]; i--)
            v[i] = v[i - 1u];
        v[i] = s->key[j];
    }
    rnd.an++;
    rnd_note(s->n == 1u ? v[0] + 12u : v[k == 3u ? 1u : k], rnd.ag);
}
static void rnd_drums(uint32_t at, uint16_t hn)
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        rnd_hit_t *h = &rnd.d[at][k];
        if (h->vel && h->skip != hn) {
            uint32_t g = rnd_loud(h->wear);
            if (g)
                rnd_hit(k, h->vel * g >> 7);
            else
                h->vel = 0;
        }
    }
}
static void rnd_tick(uint32_t n)                 /* every audio block */
{
    uint32_t k, len, any;
    rnd_step_t *s;
    if (!rnd.on)
        return;
    for (k = 0; k < RND_NOFF; k++)
        if (rnd.off[k].left) {
            rnd.off[k].left = rnd.off[k].left > n ? rnd.off[k].left - n : 0u;
            if (!rnd.off[k].left)
                cfp_off(0, rnd.off[k].note);
        }
    if (rnd.was && !rnd.stays) {                 /* (they fade: from now on) */
        for (k = 0; k < RND_N; k++)
            rnd.t[k].wear = rnd.wear;
        for (k = 0; k < 2u * RND_N; k++)
            rnd.d[k][0].wear = rnd.d[k][1].wear = rnd.d[k][2].wear = rnd.d[k][3].wear = rnd.wear;
    }
    rnd.was = rnd.stays;
    if (!rnd.run)
        return;
    rnd.pos += n;
    len = rnd_len();
    if (rnd.pos < len) {
        if (!rnd.mid && rnd.pos >= len / 2u) {
            rnd.mid = 1;
            rnd_drums(rnd.i * 2u + 1u, (uint16_t)(rnd.n * 2u + 1u));
        }
        rnd_arp();
        return;
    }
    rnd.pos -= len;
    if (rnd.pos >= len)
        rnd.pos = 0;
    rnd.plen = len;
    rnd.pi = rnd.i;
    rnd.i = rnd.nx;
    rnd.n++;
    rnd.mid = 0;
    rnd.nx = (uint8_t)(rnd.mix ? rnd_rand() : (rnd.i + 1u) % RND_N);
    s = &rnd.t[rnd.i];
    rnd.an = 0;
    if (s->n && s->skip != rnd.n) {
        uint32_t g = rnd_loud(s->wear), lo = s->key[0];
        rnd.an = rnd.arp && g;
        rnd.ag = (uint8_t)(s->vel * g >> 7);
        for (k = 1; k < s->n; k++)
            lo = s->key[k] < lo ? s->key[k] : lo;
        if (rnd.an)
            rnd_note(lo, rnd.ag);
        for (k = 0; k < s->n && g && !rnd.an; k++)
            rnd_note(s->key[k], s->vel * g >> 7);
        if (!g)
            s->n = 0;
    }
    rnd_drums(rnd.i * 2u, (uint16_t)(rnd.n * 2u));
    any = rnd_count();
    if (!any)
        rnd.run = 0;
    else if (!rnd.stays)                         /* (15 rounds of eight steps with one sound .. 3 with thirteen) */
        rnd.wear = (uint16_t)(rnd.wear + 384u / (any < 13u ? 16u - any : 3u));
}
