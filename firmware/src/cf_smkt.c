/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* The first steps: six things to do, one after the other, on the main screen under the chord's name. What a step asks for
 * blinks on the panel; everything plays as ever meanwhile, and nothing that is done instead is wrong: the step waits. It
 * begins by itself on a keyboard that has never had Coral37 (no settings kept: cf_smk.c smk_init), and by GLOBE held 1 s;
 * PATCH, or GLOBE held again, ends it. Included by cf_smk.c, main loop only; drawn by cf_smkv.c. */
#define TOUR_N 6u
static struct {
    uint8_t step;                                /* 1 .. 6; 7: the last word; 0: off */
    uint8_t yes, never, kick, keys;              /* yes: done, a friendly word first; never: not by itself (the tests);
                                                  * keys: pressed in this step */
    uint16_t snd;
    uint32_t t;                                  /* since when: the step, or its word */
    uint64_t down;
} tour;
static const char *const TOUR[TOUR_N + 1u] = {"Press any key", "Hold [MIN], press a key", "Hit [KICK]", "Press [>] for a new sound",
                                              "Press [REC]: the round", "", "That was it. Have fun!"};
static void tour_go(uint32_t step)
{
    tour.step = (uint8_t)step;
    tour.yes = tour.kick = tour.keys = 0;
    tour.t = cu.now;
    tour.snd = (uint16_t)cf_snd[CF_PART_CHORD].pos;
}
static uint32_t tour_at(void)                    /* the step whose control blinks now: on the main screen only */
{
    return tour.yes || cu.scr != SCR_HOME || smk_rd.on || pnl_ctl || cf_intro_on ? 0u : tour.step;
}
static int tour_blink(void) { return (cu.now / 250u) & 1u; }
static int tour_pad(uint32_t q) { return (tour_at() == 2u && q == 1u) || (tour_at() == 3u && q == 8u); }   /* (its role) */
static void tour_leds(void)
{
    if (tour_at() == 4u || tour_at() == 5u)
        fm1_led[tour_at() == 4u ? SMK_BTN_RIGHT : SMK_BTN_REC] = (uint8_t)tour_blink();
}
static void tour_hold(void)                      /* GLOBE held: it begins, or ends */
{
    ui_open(SCR_HOME);
    cu.scr = SCR_HOME;
    smk_name_new = 1;
    if (tour.step)
        cf_message("First steps: off");
    tour_go(!tour.step);
}
static void tour_poll(void)                      /* every frame */
{
    uint64_t k = fm1_in.keys & ~tour.down;
    int ok = 0;
    tour.down = fm1_in.keys;
    if (!tour.step || pnl_ctl || cf_intro_on)
        return;
    for (; k; k &= k - 1u)
        tour.keys += tour.keys < 9u;
    if ((tour.step == 2u || tour.step == 3u) && smk_pna.on) {   /* (a sound whose pads play notes: the chords again) */
        smk_pn.mode = 2;
        smk_pn.off_e = cf_snd[sq_live_part()].engine;
        smk_pn.off_pos = (uint16_t)cf_snd[sq_live_part()].pos;
        smk_pn_poll();
    }
    if (tour.step > TOUR_N) {
        if (cu.now - tour.t > 3000u)
            tour_go(0);
        return;
    }
    if (tour.step == TOUR_N) {                   /* in the round: three notes; its way out stays on the screen a while */
        if (!smk_rd.on || (tour.yes && cu.now - tour.t > 8000u))
            tour_go(TOUR_N + 1u);
        else if (!tour.yes && tour.keys >= 3u)
            tour.yes = 1, tour.t = cu.now;
        return;
    }
    if (tour.yes) {
        if (cu.now - tour.t > 1000u)
            tour_go(tour.step + 1u);
        return;
    }
    switch (tour.step) {
    case 1: ok = tour.keys != 0; break;
    case 2: ok = cf_sn.out.sounding && cf_sn.out.buttons && cf_sn.out.n >= 3u; break;
    case 3: ok = tour.kick; break;
    case 4: ok = tour.snd != (uint16_t)cf_snd[CF_PART_CHORD].pos; break;
    default:
        if (smk_rd.on)
            tour_go(TOUR_N);
        return;
    }
    if (ok)
        tour.yes = 1, tour.t = cu.now;
}
