/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChoralRoot FM-1 contributors; Coral37 contributors */
/* SMK-37: the two wheels, from their raw readings (0..1023, hal/smk_input.h fm1_in.wheel) to a bend and a brightness.
 * After ChoralRoot 0.47's cr_smk_wheels (the rest taken at power-on, the range that grows, the drift that is followed),
 * with two changes, so that no calibration screen is needed:
 *   the pitch wheel's rest is taken only where a rest can be (a wheel held at power-on bent for good before);
 *   the modulation wheel does nothing where it stands at power-on, wherever that is. Its zero moves down with it.
 * An end is learnt from readings that stay (0.10.1: one wrong reading made the zero too low for good, and the wheel all
 * the way down stood at 29 %), and a zero that is wrong all the same mends itself: where the wheel comes to rest at the
 * same place three times, that is its end.
 * On a tested unit: pitch raw 445..640, rest about 535, up = higher. Modulation raw 474..629, up = LOWER.
 * Pure arithmetic: the host tests run it as it is (tests/smk_wheels_test.c). One step a scan frame (1.6 ms). */
#pragma once
#include <stdint.h>

enum {
    SMKW_REST = 535, SMKW_REST_NEAR = 45,         /* where the pitch wheel's rest is looked for */
    SMKW_DEAD = 12, SMKW_END = 4,                 /* counts round the rest, and before an end, that change nothing */
    SMKW_SPAN = 80,                               /* the pitch wheel's range before its ends have been seen */
    SMKW_MOD_TOP = 485,                           /* the modulation wheel's full end before it has been seen */
    SMKW_STILL = 2, SMKW_STILL_N = 100,           /* still: within 2 counts for 0.16 s .. */
    SMKW_FAR_N = 1875,                            /* .. or for 3 s, for a rest that is somewhere else on a unit */
    SMKW_DRIFT_N = 200,
    SMKW_LEARN_N = 30,                            /* a new end stays for 48 ms .. */
    SMKW_RAW_LO = 300, SMKW_RAW_HI = 800,         /* .. and is one a wheel can have */
    SMKW_SWING = 30, SMKW_SAME = 4, SMKW_BACK_N = 3   /* came back: from 30 counts away, to within 4, three times */
};
typedef struct {
    int32_t mid, lo, hi;                          /* the pitch wheel: its rest (0: not found yet), its ends */
    int32_t off, top;                             /* the modulation wheel: its zero (the highest reading), its full end */
    int32_t last;
    uint32_t still, drift;
    int32_t off_c, top_c, m_last, m_far, back;    /* the modulation wheel's new ends, not sure yet; where it came back to */
    uint8_t off_n, top_n, m_still, back_n;
    uint8_t on;
    int16_t bend;                                 /* the results: -8192 .. 8191 */
    uint8_t mod;                                  /* 0 .. 127 */
} smk_wheels_t;

/* a reading past an end: 1 when it stayed; c: the least of what it read meanwhile (dir 1: upwards) */
static int smkw_past(int32_t m, int past, int dir, int32_t *c, uint8_t *n)
{
    if (!past || m < SMKW_RAW_LO || m > SMKW_RAW_HI) {
        *n = 0;
        return 0;
    }
    if (!*n || (dir > 0 ? m < *c : m > *c))
        *c = m;
    if (++*n < SMKW_LEARN_N)
        return 0;
    *n = 0;
    return 1;
}
static void smk_wheels_step(smk_wheels_t *w, int32_t p, int32_t m)
{
    int32_t d, b = 0, x, span;
    if (!w->on) {
        w->on = 1;
        w->off = m;
        w->top = m < SMKW_MOD_TOP ? m : SMKW_MOD_TOP;
        w->last = p;
        w->m_last = w->m_far = m;
        if (p >= SMKW_REST - SMKW_REST_NEAR && p <= SMKW_REST + SMKW_REST_NEAR)
            w->mid = p;
    }
    d = p - w->last;
    if (d > SMKW_STILL || d < -SMKW_STILL) {
        w->last = p;
        w->still = 0;
    } else if (w->still < 0xFFFFu) {
        w->still++;
    }
    if (!w->mid && ((w->still >= SMKW_STILL_N && p >= SMKW_REST - SMKW_REST_NEAR && p <= SMKW_REST + SMKW_REST_NEAR) ||
                    w->still >= SMKW_FAR_N))
        w->mid = p;
    if (w->mid) {
        if (!w->hi) {
            w->lo = w->mid - SMKW_SPAN;
            w->hi = w->mid + SMKW_SPAN;
        }
        if (p < w->lo)
            w->lo = p;
        if (p > w->hi)
            w->hi = p;
        d = p - w->mid;
        if (d > -SMKW_DEAD && d < SMKW_DEAD) {
            if (++w->drift > SMKW_DRIFT_N) {      /* resting: the rest follows a slow drift */
                w->drift = 0;
                w->mid += d > 0 ? 1 : d < 0 ? -1 : 0;
            }
        } else {
            w->drift = 0;
            span = (d > 0 ? w->hi - w->mid : w->mid - w->lo) - SMKW_DEAD - SMKW_END;
            x = d > 0 ? d - SMKW_DEAD : d + SMKW_DEAD;
            b = x * (d > 0 ? 8191 : 8192) / (span > 20 ? span : 20);
            b = b < -8192 ? -8192 : b > 8191 ? 8191 : b;
        }
    }
    w->bend = (int16_t)b;
    if (smkw_past(m, m > w->off, 1, &w->off_c, &w->off_n))
        w->off = w->off_c;
    if (smkw_past(m, m < w->top, -1, &w->top_c, &w->top_n))
        w->top = w->top_c;
    d = m - w->m_last;
    if (d > SMKW_STILL || d < -SMKW_STILL) {
        w->m_last = m;
        w->m_still = 0;
    } else if (w->m_still < SMKW_STILL_N && ++w->m_still == SMKW_STILL_N && m > w->m_far + SMKW_SWING) {
        d = m - w->back;                          /* (it came down, and stands: at its end, or is the hand there?) */
        w->back_n = (uint8_t)(d >= -SMKW_SAME && d <= SMKW_SAME ? w->back_n + 1u : 1u);
        if (w->back_n == 1u || m > w->back)
            w->back = m;
        w->m_far = m;
        if (w->back_n >= SMKW_BACK_N) {
            w->back_n = 0;
            if (w->off - w->back > SMKW_DEAD - 4 && w->off - w->back < (w->off - w->top) / 2)
                w->off = w->back;
        }
    }
    if (m < w->m_far)
        w->m_far = m;
    span = w->off - w->top - SMKW_DEAD - SMKW_END;
    x = w->off - m - SMKW_DEAD;
    x = x <= 0 || span < 20 ? 0 : x * 127 / span; /* (no range yet: the wheel was at its full end at power-on) */
    w->mod = (uint8_t)(x > 127 ? 127 : x);
}
