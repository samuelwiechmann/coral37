/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* The surprise: NOTE REPEAT on the SEQUENCER changes the pattern shown a little, so it goes well after the one it was
 * made from: a second part. Copy A to B, press it on B. Each press is another variation of the music as it was before the
 * first one (that is the undo: SEQ REC held brings it back), never of the last variation. While the pattern plays it comes
 * in at the next bar line (cf_seqp.c sq_swap).
 *
 * The rules. The key is the major scale that holds most of the notes. The chords keep their rhythm; one or two of them
 * (more in a long row) go to a relative, a third or a fourth away on the scale: C to Am, F to Dm, G to Em. The first one
 * most often; the last stays or becomes the fifth, so it leads back. What the bass and the layer play under a chord goes
 * with it; one or two notes besides go to their neighbour on the scale. No chords: the notes alone change so. The drums
 * keep kick and snare on the beats; one or two soft hits come or go, and sometimes the last beat is a small fill.
 * Included by cf_smk.c, main loop only. */

static uint32_t sx_seed;
static uint32_t sx_rnd(uint32_t n)               /* 0 .. n - 1 */
{
    sx_seed ^= sx_seed << 13;
    sx_seed ^= sx_seed >> 17;
    sx_seed ^= sx_seed << 5;
    return (sx_seed >> 8) % n;
}
#define SX_MAJ 0xAB5u                            /* 0 2 4 5 7 9 11 */
static uint32_t sx_key;                          /* the major key found: its tonic */
static int sx_in(uint32_t note) { return (SX_MAJ >> ((note + 12u - sx_key) % 12u)) & 1u; }
/* a note's place on the scale, counted from the tonic below MIDI 0 (a note off the scale: the place under it), and back */
static int sx_step(uint32_t note)
{
    static const uint8_t D[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
    uint32_t n = note + 12u - sx_key;
    return (int)(n / 12u * 7u + D[n % 12u]);
}
static uint8_t sx_note(int step)
{
    static const uint8_t S[7] = {0, 2, 4, 5, 7, 9, 11};
    int n;
    step = step < 7 ? 7 : step;
    n = step / 7 * 12 + S[step % 7] + (int)sx_key - 12;
    while (n > 108)
        n -= 12;
    return (uint8_t)(n < 0 ? n + 12 : n);
}
static uint8_t sx_near(uint32_t note, uint32_t was)   /* .. in the octave nearest to where it was */
{
    while (note > was + 6u)
        note -= 12u;
    while (note + 6u < was)
        note += 12u;
    return (uint8_t)note;
}
static int sx_deg(uint32_t pc) { return sx_in(pc) ? sx_step(pc) % 7 : -1; }

static int sx_chord(const sq_ev_t *e) { return e->trk == SQ_CHORDS && (e->n >= 3u || (e->mask & (e->mask - 1u))); }
static uint32_t sx_pcs(const sq_ev_t *e)
{
    uint32_t i, m = 0;
    for (i = 0; i < e->n; i++)
        m |= 1u << e->note[i] % 12u;
    return m;
}
/* a chord's root: a pad's chord knows it; in the hand's one a third and a fifth stand on it, the lowest note first */
static uint32_t sx_root(const sq_ev_t *e)
{
    uint32_t i, m = sx_pcs(e);
    if (e->mask & (e->mask - 1u))
        return e->root % 12u;
    for (i = 0; i < e->n; i++) {
        uint32_t r = e->note[i] % 12u, x = (m | m << 12) >> r;
        if (x & (1u << 3 | 1u << 4) && x & (1u << 6 | 1u << 7 | 1u << 8))
            return r;
    }
    return e->note[0] % 12u;
}
/* the key: the major scale that holds most of the time played. As many in two: the one that is set, or else the one
 * whose tonic or sixth the first chord stands on */
static void sx_find_key(const sq_pat_t *p, int first)
{
    uint32_t w[12] = {0}, i, k, set = 0, best = 0;
    int most = -1, bits = -1;
    for (i = 0; i < p->nev; i++) {
        const sq_ev_t *e = &p->ev[i];
        for (k = 0; k < e->n; k++)
            w[e->note[k] % 12u] += e->len;
        for (k = 0; k < e->nb; k++)
            w[e->bass[k] % 12u] += e->len;
    }
    for (k = 0; k < 12u; k++) {                  /* (the set scale's major: the one that shares most with it) */
        uint32_t m = CF_SCALES[cs.chord.scale % CF_NSCALES].mask, on = 0;
        for (i = 0; i < 12u; i++)
            on += (m >> i) & 1u && (SX_MAJ >> ((i + cs.chord.tonic + 12u - k) % 12u)) & 1u;
        if ((int)on > bits || ((int)on == bits && k == cs.chord.tonic % 12u))
            bits = (int)on, set = k;
    }
    for (k = 0; k < 12u; k++) {
        int s = 0;
        for (i = 0; i < 12u; i++)
            s += (SX_MAJ >> ((i + 12u - k) % 12u)) & 1u ? (int)w[i] * 4 : 0;
        s += k == set ? 2 : first >= 0 && ((uint32_t)first == k || (uint32_t)first == (k + 9u) % 12u);
        if (s > most)
            most = s, best = k;
    }
    sx_key = best;
}
/* a chord d places along the scale, from root r to its new one: the shape that lies nearest to where it was */
static void sx_chord_move(sq_ev_t *e, int d, uint32_t r, int bare)   /* bare: no bass under it: the root stays below */
{
    uint8_t t[6], best[6];
    int k, x, n = 0, low = 1 << 20, own = e->note[0] % 12u == r;
    uint32_t to = (uint32_t)sx_note(sx_step(r + 60u) + d) % 12u, m;
    for (k = 0; k < e->n; k++) {
        uint8_t v = sx_note(sx_step(e->note[k]) + d);
        if (!n || v != t[n - 1])                 /* (two that fell on one place) */
            t[n++] = v;
    }
    for (x = -2; x <= 2; x++) {                  /* the lowest x up an octave, or the highest down */
        uint8_t c[6];
        int cost = 0;
        for (k = 0; k < n; k++) {
            int j = (k + x + 2 * n) % n;
            c[k] = (uint8_t)(t[j] + 12 * ((k + x + 2 * n) / n - 2));
        }
        for (k = 0; k < n; k++)
            cost += c[k] > e->note[k] ? c[k] - e->note[k] : e->note[k] - c[k];
        cost = cost * 4 + (x < 0 ? -x : x) + (bare && own && c[0] % 12u != to ? 14 : 0);
        for (k = 0; k + 1 < n; k++)
            cost += c[k] >= c[k + 1] ? 1000 : 0;
        if (cost < low)
            low = cost, memcpy(best, c, sizeof best);
    }
    memcpy(e->note, best, sizeof e->note);
    e->n = (uint8_t)n;
    for (k = 0; k < e->nb; k++)
        e->bass[k] = sx_near(sx_note(sx_step(e->bass[k]) + d), e->bass[k]);
    e->root = (uint8_t)to;
    e->rootkey = 0xFF;                           /* (its keys are not those it was played with) */
    m = sx_pcs(e);
    m = ((m | m << 12) >> to) & 0xFFFu;
    if (e->mask & (e->mask - 1u)) {
        e->mask = (uint16_t)(m | 1u);
        e->btns = (uint16_t)(m & 1u << 3 ? (m & 1u << 6 && !(m & 1u << 7) ? 1u : 2u) : m & 1u << 4 ? 4u : 8u);
    }
}
/* one note, or two at once: d places along the scale */
static void sx_shift(sq_ev_t *e, int d, int near)
{
    uint32_t k;
    for (k = 0; k < e->n; k++) {
        uint8_t v = sx_note(sx_step(e->note[k]) + d);
        e->note[k] = near ? sx_near(v, e->note[k]) : v;
    }
    for (k = 0; k < e->nb; k++)
        e->bass[k] = sx_near(sx_note(sx_step(e->bass[k]) + d), e->bass[k]);
    e->root = (uint8_t)(e->note[0] % 12u);
    e->rootkey = 0xFF;
    e->btns = 0;
}
/* a relative of a chord, by degree (0: I .. 6: vii), the nearest one most often */
static int sx_relative(int deg)
{
    static const uint8_t R[7][3] = {{5, 3, 2}, {3, 5, 4}, {0, 5, 4}, {1, 5, 0}, {2, 1, 0}, {3, 1, 0}, {4, 1, 4}};
    uint32_t x = sx_rnd(10);
    return R[deg][x < 5u ? 0 : x < 8u ? 1 : 2];
}
static void sx_fill(uint32_t *h, uint32_t i, uint32_t v)   /* (never over a hit that is there: it may be a loud one) */
{
    if (!sq_hit(*h, i))
        sq_hit_put(h, i, v);
}
/* the drums: a soft hit or two come or go, off the beat; sometimes the last beat is a fill */
static void sx_drums(sq_pat_t *p)
{
    static const uint8_t L[6] = {DM_H, DM_S, DM_K, DM_H, DM_O, DM_R};
    uint32_t st = sq_dsteps(), pb = st / sq_beats, b0 = sq_ts(p, SQ_DRUMS), nb = sq_tbars(p, SQ_DRUMS), used = 0, l, b, i, go, tries;
    if (!sq_own(p, SQ_DRUMS))
        return;
    for (l = 0; l < SQ_NLANE; l++)
        for (b = b0; b < b0 + nb; b++)
            used |= (p->hit[l][b] != 0u) << l;
    if (sx_rnd(3) == 0u) {                       /* the fill: after the last beat's own hit */
        uint32_t kind = sx_rnd(3), *h;
        b = b0 + nb - 1u;
        for (i = st - pb + 1u; i < st; i++) {
            uint32_t k = i - (st - pb);
            sq_hit_put(&p->hit[DM_H][b], i, 0);
            if (kind == 0u) {                    /* (the snare, louder and louder) */
                h = &p->hit[DM_S][b];
                sx_fill(h, i, k * 2u < pb ? SQV_SOFT : SQV_MID);
            } else if (kind == 1u) {             /* (the toms, down) */
                h = &p->hit[k == 1u ? DM_HT : k == 2u ? DM_MT : DM_LT][b];
                sx_fill(h, i, SQV_MID);
            } else if (k + 2u >= pb) {           /* (two at the end) */
                h = &p->hit[DM_S][b];
                sx_fill(h, i, k + 1u == pb ? SQV_MID : SQV_SOFT);
            }
        }
        go = sx_rnd(2);
    } else {
        go = 1u + sx_rnd(2);
    }
    for (tries = 0; tries < 24u && go; tries++) {
        uint32_t *h;
        l = L[sx_rnd(6)];
        if (!((used >> l) & 1u))
            continue;
        b = b0 + sx_rnd(nb);
        i = sx_rnd(st);
        if (i % pb == 0u)
            continue;
        h = &p->hit[l][b];
        if (sq_hit(*h, i)) {
            if (sq_hit_vel(*h, i) == SQV_LOUD)
                continue;
            sq_hit_put(h, i, 0);
        } else {
            if (l == DM_K && i % pb != pb / 2u && i + 1u != st)   /* (a kick between: on the half beat, or as a pickup) */
                continue;
            if ((l == DM_K || l == DM_S) && (sq_hit(p->hit[DM_K][b], i) || sq_hit(p->hit[DM_S][b], i)))
                continue;
            if (l == DM_O && !sq_hit(p->hit[DM_H][b], i))   /* (the open one in place of a closed one) */
                continue;
            if (l == DM_O)
                sq_hit_put(&p->hit[DM_H][b], i, 0);
            sq_hit_put(h, i, SQV_SOFT);
        }
        go--;
    }
}
/* the variation of o in p */
static void sx_vary(sq_pat_t *p, const sq_pat_t *o)
{
    uint8_t at[SQ_NEV], blk[SQ_NEV];             /* the chords in time; the run of one chord each belongs to */
    int8_t deg[SQ_NEV], to[SQ_NEV];
    uint32_t i, k, n = 0, nb = 0, len, c0 = sq_ts(o, SQ_CHORDS), cn = sq_tbars(o, SQ_CHORDS), last = 0, lead, m, moved = 0;
    int first = -1, tries, bare = !sq_own(o, SQ_BASS);
    *p = *o;
    if (p->follow) {                             /* (the notes as they sound: from here on they are written ones) */
        for (i = 0; i < p->nev; i++) {
            sq_ev_t now;
            if (sq_resolve(&squ_cm, &p->ev[i], &cs.chord, &now))
                p->ev[i] = now;
        }
        p->follow = 0;
        p->tonic = cs.chord.tonic;
        p->scale = cs.chord.scale;
    }
    for (i = 0; i < p->nev; i++) {               /* the chords that play, in time */
        const sq_ev_t *e = &p->ev[i];
        if (!sx_chord(e) || !sq_ev_on(e) || e->bar < c0 || e->bar >= c0 + cn)
            continue;
        for (k = n++; k && sq_ev_start(p, &p->ev[at[k - 1u]]) > sq_ev_start(p, e); k--)
            at[k] = at[k - 1u];
        at[k] = (uint8_t)i;
    }
    if (n)
        first = (int)sx_root(&p->ev[at[0]]);
    sx_find_key(p, first);
    for (i = 0; i < n; i++) {
        uint32_t pcs = sx_pcs(&p->ev[at[i]]);
        if (!i || pcs != last) {
            deg[nb] = to[nb] = (int8_t)sx_deg(sx_root(&p->ev[at[i]]));
            nb++;
        }
        last = pcs;
        blk[i] = (uint8_t)(nb - 1u);
    }
    lead = nb ? nb - 1u : 0u;
    for (tries = 0; tries < 24 && nb; tries++) {
        uint32_t want = nb < 3u ? 1u + (nb == 2u && sx_rnd(3) == 0u) : 1u + sx_rnd(nb < 6u ? 2 : 3), ok = 1;
        memcpy(to, deg, nb);
        moved = 0;
        if (deg[0] >= 0 && sx_rnd(100) < 70u) {
            to[0] = (int8_t)sx_relative(deg[0]);
            moved++;
        }
        if (moved < want && nb > 1u && deg[lead] >= 0 && deg[lead] != 4 && sx_rnd(100) < 50u) {
            to[lead] = deg[0] == 5 && deg[lead] != 2 && sx_rnd(5) < 2u ? 2 : 4;   /* (back to Am: Em or G) */
            moved++;
        }
        for (k = 0; k < 12u && moved < want && nb > 2u; k++) {
            i = 1u + sx_rnd(nb - 2u);
            if (deg[i] >= 0 && to[i] == deg[i]) {
                to[i] = (int8_t)sx_relative(deg[i]);
                moved++;
            }
        }
        for (i = 0; i < nb; i++) {               /* (no chord twice in a row that was not, no end like the beginning) */
            if (i + 1u < nb && to[i] == to[i + 1u] && deg[i] != deg[i + 1u])
                ok = 0;
            if (i == lead && nb > 2u && to[i] == to[0] && deg[i] != deg[0])
                ok = 0;
        }
        if (moved && ok)
            break;
        moved = 0;
    }
    if (!moved)
        memcpy(to, deg, nb);
    len = cn * SQ_U;
    for (i = 0; i < p->nev && moved; i++) {      /* what the bass and the layer play goes with the chord under it */
        sq_ev_t *e = &p->ev[i];
        uint32_t t0 = sq_ts(p, e->trk), tn = sq_tbars(p, e->trk), u;
        int d;
        if (sx_chord(e) || !sq_ev_on(e) || e->bar < t0 || e->bar >= t0 + tn || tn % cn)
            continue;                            /* (a track shorter than the chords comes again under others: it stays) */
        u = ((e->bar - t0) * SQ_U + e->pos) % len;
        for (k = n; k > 1u && sq_ev_start(p, &p->ev[at[k - 1u]]) - c0 * SQ_U > u; k--)
            ;
        if (e->trk == SQ_CHORDS && k < n && !(sx_pcs(e) & ~sx_pcs(&p->ev[at[k]])) &&
            sq_ev_end(p, e) + 6u >= sq_ev_start(p, &p->ev[at[k]]))
            k++;                                 /* (a hand that had not all its keys down yet: the chord it becomes) */
        d = to[blk[k - 1u]] - deg[blk[k - 1u]];
        d = d > 3 ? d - 7 : d < -3 ? d + 7 : d;
        if (d)
            sx_shift(e, d, e->trk == SQ_BASS);
    }
    for (i = 0; i < n && moved; i++) {
        sq_ev_t *e = &p->ev[at[i]];
        int d = to[blk[i]] - deg[blk[i]];
        d = d > 3 ? d - 7 : d < -3 ? d + 7 : d;
        if (d)
            sx_chord_move(e, d, sx_root(e), bare && !e->nb);
    }
    /* one or two notes to their neighbours: the layer's; without chords the keys' own, or the bass's */
    for (k = SQ_LAYER; k < 8u; k = k == SQ_LAYER ? SQ_CHORDS : k == SQ_CHORDS ? SQ_BASS : 8u) {
        uint32_t c = 0;
        uint8_t in[SQ_NEV];
        for (i = 0; i < p->nev; i++)
            if (p->ev[i].trk == k && !sx_chord(&p->ev[i]) && sq_trk_plays(p, k, p->ev[i].bar) && sq_ev_on(&p->ev[i]))
                in[c++] = (uint8_t)i;
        if (k != SQ_LAYER && (n || moved))       /* (the chords have changed: enough) */
            break;
        if (c < 2u && k == SQ_LAYER)
            continue;
        if (!c)
            continue;
        m = k == SQ_LAYER && n ? 1u + (c > 5u && sx_rnd(2)) : 1u + sx_rnd(1u + c / 3u > 3u ? 3u : 1u + c / 3u);
        for (i = 0; i < 16u && m; i++) {
            uint32_t j = sx_rnd(c), x;
            sq_ev_t *e = &p->ev[in[j]];
            int d = sx_rnd(2) ? 1 : -1;
            uint8_t v = sx_note(sx_step(e->note[0]) + d);
            if (c > 2u && sq_ev_start(p, e) == sq_ts(p, k) * SQ_U)   /* (the first one: where the tune begins) */
                continue;
            for (x = 0; x < c && !(p->ev[in[x]].note[0] == v && (sq_ev_end(p, &p->ev[in[x]]) + 12u >= sq_ev_start(p, e) &&
                                                                 sq_ev_start(p, &p->ev[in[x]]) <= sq_ev_end(p, e) + 12u)); x++)
                ;
            if (x < c && c > 2u)                 /* (not the note beside it once more) */
                continue;
            sx_shift(e, d, 0);
            m--;
        }
        moved = 1;
    }
    sx_drums(p);
}

static struct { uint8_t pat, wait; uint32_t res, from, notes; } sx;   /* the pattern varied last (+ 1): the checks of what came out
                                                  * (its notes alone too), and of what it was made from */
static uint32_t sx_sum(const sq_pat_t *p) { return cfs_fnv(p, sizeof *p); }
static uint32_t sx_tune(const sq_pat_t *p)       /* its notes: which and when */
{
    uint32_t i, k, h = 17;
    for (i = 0; i < p->nev; i++)
        for (h = h * 31u + p->ev[i].bar * SQ_U + p->ev[i].pos, k = 0; k < p->ev[i].n; k++)
            h = h * 31u + p->ev[i].note[k];
    return h;
}
static void sx_put(void)                         /* the variation made goes in now */
{
    fm1_irq_off();
    if (sq_swap)
        sq_st.pat[(sq_swap - 1u) % SQ_NPAT] = sq_swap_p;
    sq_swap = 0;
    fm1_irq_on();
}
static void smk_surprise(void)                   /* NOTE REPEAT */
{
    uint32_t t, r = 0;
    int again;
    if (squ_rec_on() || sqk.on)
        return;
    if (squ.pat >= SQ_NPAT) {
        cf_message("Choose a pattern first");
        return;
    }
    if (sq_swap && sq_swap != squ.pat + 1u)
        sx_put();
    if (!sq_has(squ.pat)) {
        cf_message("Record something first");
        return;
    }
    sq_commit();
    again = sx.pat == squ.pat + 1u && sqh.has && sqh.pat == squ.pat && sx.from == sx_sum(&sqh.undo) &&
            sx.res == sx_sum(sq_swap ? &sq_swap_p : sq_cur());
    fm1_irq_off();
    sq_swap = 0;
    fm1_irq_on();
    if (!again)
        sq_touch_pat(squ.pat);
    sx.from = sx_sum(&sqh.undo);
    sx_seed ^= cu.now * 2654435761u + fm1_ticks();
    sx_seed |= 1u;
    for (t = 0; t < 16u; t++) {                  /* (never the same twice, never the original; the notes change too, while
                                                  * there are some that can) */
        sx_vary(&sq_swap_p, &sqh.undo);
        r = sx_sum(&sq_swap_p);
        if (r != sx.from && (!again || r != sx.res) && (t > 11u || !again || sx_tune(&sq_swap_p) != sx.notes))
            break;
    }
    sx.res = r;
    sx.notes = sx_tune(&sq_swap_p);
    sx.pat = (uint8_t)(squ.pat + 1u);
    sqh.last = cu.now;
    sq_dirty = 1;
    sq_changed_ms = cu.now;
    RING_PUBLISH();
    sq_swap = (uint8_t)(squ.pat + 1u);
    sx.wait = 1;
    if (!sqp.on || sqp.pat != squ.pat)
        sx_put();
    cf_message(again ? "Another variation\nhold [REC]: the original" : "Surprise!\nhold [REC]: the original");
}
static void sx_poll(void)                        /* every frame: it stopped before the bar line came */
{
    if (sq_swap && (!sqp.on || sqp.pat != sq_swap - 1u))
        sx_put();
    if (sx.wait && !sq_swap) {                   /* (it is in: only now what is to be kept) */
        sx.wait = 0;
        sq_dirty = 1;
        sq_changed_ms = cu.now;
    }
}
