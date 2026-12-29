/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 CoralFlower contributors; Coral37 contributors
 * Ported to the M-Vave SMK-37 by andrii.tsyhanok (ra5ta). */
/* Coral37's own layout of the SMK-37: what its keys, pads, buttons, knobs, faders, wheels and pedal do, the lights,
 * the controller mode (BT) and the hardware check. Included by cf_ui.c, main loop only. The screens: cf_smkv.c.
 *
 * The rules (DESIGN.md): it starts as it was left, ready to play, and PATCH leads back to the first start from anywhere; no common action needs two
 * buttons; the buttons that play (CHORD, ARP, NOTE REPEAT, SCALE, SEQ PLAY, SEQ REC) act at once, those with a page
 * (SEQ, FX, PARA, GLOBE) open it, and close it again; a light is on while its function is on, and only SEQ REC blinks,
 * while the SEQUENCER records. SEQ REC on the main screen: the round (cf_smkd.c). */
#include "smk_wheels.h"

static smk_wheels_t smk_wh;
static uint8_t smk_fbank, smk_kbank;             /* FADER BANK: 0 the effects, 1 the fifth and sixth, 2 the volumes; KNOB
                                                  * BANK: the second set */
static struct {
    uint8_t on;                                  /* the check is open */
    uint8_t key, vel, pad, pvel, btn;            /* the last key, pad and button (+ 1; 0: none yet) */
    uint64_t keys;
    int16_t enc[FM1_NENC];                       /* each knob's clicks since the check opened */
} smk_ck;
static struct {                                  /* the name and value of the control moved last (cf_smkv.c) */
    char name[20], val[24];
    int16_t bar;                                 /* 0..255, -1 none */
    uint8_t list;                                /* 1 + the part whose sound it is: with its neighbours in the list */
    uint32_t until;
} smk_pop;
static struct { uint32_t t; uint8_t used; } smk_para;   /* PARA down in a track (0: up); it moved something */
static uint32_t smk_rep_t;                       /* NOTE REPEAT went down when it switched itself on (0: it is up again) */
static void smk_rep_set(int on)
{
    smk_repeat = (uint8_t)on;
    smk_rep_t = on && cu.now ? cu.now : 0u;
    cf_send_config();
}
static struct { uint8_t btn, fired; int8_t oct; uint32_t t; } smk_long;   /* button down (+ 1), for a long press */
static uint8_t smk_bass;                         /* bass alone on the keys (OCTAVE - held on HOME; not kept) */
static uint8_t smk_fx_mask;                      /* the effects FX, held, switched off (it brings them back) */
#define SMK_FX_FOUR (1u << CFX_FILTER | 1u << CFX_DIST | 1u << CFX_PHASER | 1u << CFX_REVERB)
/* the faders are the effects that are on, in the FX panel's order. The effect of fader i now: 0xFF none, 0xF0 + 0..3 the
 * volumes (chords, bass, drums; the fourth: none) */
static uint32_t smk_fx_of(uint32_t i)
{
    uint32_t k, on = cs.fx.on ? cs.fx.on : smk_fx_mask;
    if (smk_fbank == 2u)
        return i < 3u ? 0xF0u + i : 0xFFu;
    i += smk_fbank * 4u;
    for (k = 0; k < CFX_N; k++)
        if ((on >> cs.fx.order[k]) & 1u && i-- == 0u)
            return cs.fx.order[k];
    return 0xFFu;
}
static uint32_t smk_fx_count(void) { return (uint32_t)__builtin_popcount(cs.fx.on ? cs.fx.on : smk_fx_mask); }
/* the first start and PATCH: filter, distortion, phaser and reverb on the four faders (the player's pick, 0.11), the
 * filter open, the next two at nothing */
static void smk_fx_four(void)
{
    if (!((cs.fx.on >> CFX_FILTER) & 1u))
        cs.fx.v[CFX_FILTER][0] = 0, cs.fx.v[CFX_FILTER][1] = 99;
    if (!((cs.fx.on >> CFX_DIST) & 1u))
        cs.fx.v[CFX_DIST][0] = 0;
    if (!((cs.fx.on >> CFX_PHASER) & 1u))
        cs.fx.v[CFX_PHASER][2] = 0;
    cs.fx.on = SMK_FX_FOUR;
}
/* the filter's fader: down it does nothing, as every effect's fader; the further up, the more it takes away. A low-pass:
 * from open to about 220 Hz, never silent; a high-pass from the bottom up */
static uint8_t smk_lpf_at(uint32_t type, int v)  /* a fader's 0 .. 127: the cutoff */
{
    return (uint8_t)(type == 0u ? 99 - v * 84 / 127 : type == 2u ? v * 84 / 127 : 15 + v * 84 / 127);
}
static uint32_t smk_lpf_pc(const cf_fx_t *f)     /* .. and back, in percent */
{
    int c = f->v[CFX_FILTER][1], t = f->v[CFX_FILTER][0];
    return (uint32_t)clampi((t == 0 ? 99 - c : t == 2 ? c : c - 15) * 100 / 84, 0, 100);
}
static uint8_t smk_pedal_on;                     /* the sustain pedal is down */
static uint8_t smk_sus;                          /* GRAND PIANO: its sustain pad (the last drum pad) is on */
static uint32_t smk_sus_t;
static uint8_t smk_tempo_set;                    /* the tempo was set by hand (K8): SEQ leaves it */
#ifdef CF_REMOTE_USB
#define SMK_REMOTE() cf_remote_active
#else
#define SMK_REMOTE() 0
#endif
static uint8_t cf_remote_twin;                   /* .. and the host is Coral37 itself, on a computer (cf_smkr.c) */
static uint8_t smk_fol_on;                       /* .. or it follows the keyboard as it plays (cf_smkr.c) */
#define SMK_TWIN() (SMK_REMOTE() && cf_remote_twin)
static uint8_t smk_name_new;                     /* PATCH: the chord's name leaves the screen (cf_smkv.c) */
static uint8_t smk_mod_new;                      /* the modulation wheel moved: its name to show */

/* KNOB BANK, FADER BANK: what the knobs (1) or the faders (2) do now, on the main screen for a few seconds, longer
 * while they turn; hi: the one that moved last (1..8). A key or another button closes it */
static struct { uint8_t kind, hi; uint32_t until; } smk_sheet;
static int smk_pet(void) { return cf_snd[CF_PART_CHORD].engine == ENGI_PET && trk[CF_PART_CHORD].p[P_E0] < 2; }   /* CAT, DOG */
static int smk_piano(void) { return cf_snd[CF_PART_CHORD].engine == ENGI_PET && trk[CF_PART_CHORD].p[P_E0] == 2; }
static const char *const SMK_PET[2][4] = {{"PRR", "MEW", "MEOW", "PURR"}, {"WOOF", "ARF", "HOWL", "GRR"}};   /* the calls of the
                                                  * lower four pads; the upper ones are drums (eng_animal.c AN_PAD) */
/* a pad's light: its colour (0..63: cf_smkcol.h), how bright (0..18); a pad that is held is as bright as it is pressed */
static void smk_led(uint32_t i, const uint8_t *c, uint32_t m)
{
    uint32_t pr = SMK_PRESS() ? fm1_in.pad_press[i] : 0u;
    if (pr)
        m = 7u + pr * 11u / 127u;
    padled_set(i, (uint8_t)((c[0] * m + 4u) / 9u), (uint8_t)((c[1] * m + 4u) / 9u), (uint8_t)((c[2] * m + 4u) / 9u));
}
static void smk_sheet_at(uint32_t kind, uint32_t hi)
{
    if (smk_sheet.kind != kind)
        return;
    smk_sheet.hi = (uint8_t)hi;
    smk_sheet.until = cu.now + 5000u;
}
static void smk_show(const char *name, const char *val, int bar)
{
    str_cpy(smk_pop.name, name, sizeof smk_pop.name);
    str_cpy(smk_pop.val, val, sizeof smk_pop.val);
    smk_pop.bar = (int16_t)bar;
    smk_pop.list = 0;
    smk_pop.until = cu.now + 1200u;
    if (!smk_pop.until)
        smk_pop.until = 1;
    cu.pop = POP_NONE;
}
static void smk_show_n(const char *name, int v, const char *unit, int bar)
{
    char b[16];
    kint(b, v, unit);
    smk_show(name, b, bar);
}

static const char *const SMK_BTN_NAME[FM1_NBTN] = {
    "KNOB BANK", "FADER BANK", "<", ">", "OCTAVE -", "OCTAVE +", "ARP", "NOTE REPEAT", "SCALE",
    "CHORD", "GLOBE", "BT", "PATCH", "PARA", "FX", "SEQ", "SEQ PLAY", "SEQ REC"};
#include "cf_smkp.c"                             /* the panel over USB */

/* ------------------------------------------------------- keys and pads --- */
static const int8_t SMK_PADS_OWN[SMK_NPAD] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static const uint8_t SMK_TOP_KEY[CF_TOP_NBTN] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};   /* the FM-1's upper keys */
#define SMK_HOLD_KEY 20                          /* (its HOLD: cf_chord.c) */
static const uint8_t SMK_PAD_LANE[8] = {DM_K, DM_S, DM_C, DM_H, DM_O, DM_MT, DM_R, DM_B};
static uint8_t smk_ctap;                         /* the pad of the chord kept is down, alone (1 + pad): let go, it ends the chords */
static uint32_t smk_ctap_t;
static uint16_t smk_cdown;                       /* the chord pads the player has down */
static uint8_t smk_ctouch;                       /* a key was played since the last one went down */
static uint32_t smk_pad_role(uint32_t p);
static uint32_t smk_lane_pad(uint32_t l);
static void smk_quiet(void);
#include "cf_smkd.c"                             /* the round */

/* the pads as an instrument: sixteen notes of the key, the lower row from its root up, the upper row the same an octave
 * higher. By itself for the sounds that one hits or that swell (the first SMK_PN_AUTO of the list); CHORD gives the chord
 * and drum pads back, until another sound; CHORD held: any sound on the pads, until CHORD again or PATCH. What pressing a
 * pad harder does is the sound's too (cf_out.c smk_pn_tick) */
static const struct { uint8_t e, gest; const char *name; } SMK_PN_SND[] = {
    {ENGI_FM6, SMK_G_PULSE, "VIBRAPHONE"}, {ENGI_FM6, SMK_G_ROLL, "MARIMBA"}, {ENGI_FM6, SMK_G_ROLL, "STEEL DRUM"},
    {ENGI_FM6, SMK_G_ROLL, "HARP"}, {ENGI_FM6, SMK_G_SWELL, "BRASS"}, {ENGI_FM6, SMK_G_SWELL, "BRASS SECT"},
    {ENGI_VA, SMK_G_SWELL, "SYNTH BRASS"}, {ENGI_VA, SMK_G_SWELL, "SOFT BRASS"},
#define SMK_PN_AUTO 8u
    {ENGI_FM6, SMK_G_PULSE, "RHODES"}, {ENGI_FM6, SMK_G_PULSE, "BELLS"}, {ENGI_FM6, SMK_G_PULSE, "DX TINE"},
    {ENGI_VA, SMK_G_PULSE, "SOFT BELLS"}, {ENGI_VA, SMK_G_PULSE, "DREAM BELLS"}, {ENGI_FM6, SMK_G_ROLL, "PLUCK"},
    {ENGI_FM6, SMK_G_ROLL, "CLAVINET"}, {ENGI_FM6, SMK_G_ROLL, "PIANO"}, {ENGI_VA, SMK_G_ROLL, "GLOW PLUCK"},
    {ENGI_VA, SMK_G_ROLL, "CLAV"}};
static const char *const SMK_PN_HINT[4] = {"", "Press on: it rolls", "Press on: it pulses", "Press on: it swells"};
static struct {
    uint8_t mode, algo, gest;                    /* 0 by the sound, 1 always, 2 not for this one; CHORD's before its press */
    uint8_t off_e, id[SMK_NPAD];                 /* .. this one; the root each pad down plays */
    uint16_t off_pos;
} smk_pn;
static uint32_t smk_pn_root(uint32_t p)          /* a pad's root, as a key's */
{
    uint32_t t = cs.chord.tonic % 12u;
    return (t < 5u ? 60u : 48u) + t + (uint32_t)cf_scale_step(cs.chord.scale, (int)(p & 7u)) + (p < 8u ? 12u : 0u);
}
static uint32_t smk_pn_note(uint32_t p)          /* .. the note it sounds */
{
    return (uint32_t)clampi((int)smk_pn_root(p) + 12 * (cs.chord.octave + CF_OCT_BASE), 0, 127);
}
static uint32_t smk_pn_hue(uint32_t p)           /* .. its colour (smk_rd_col): the degree's */
{
    static const uint8_t HUE[7] = {0, 1, 2, 3, 6, 4, 7};
    uint32_t i = p & 7u, n = 1;
    while (n < 7u && cf_scale_step(cs.chord.scale, (int)n) < 12)
        n++;
    return HUE[i % n];
}
static void smk_pn_poll(void)                    /* every frame: do the pads play notes now */
{
    uint32_t part = sq_live_part(), i, on;
    const uint8_t e = cf_snd[part].engine;
    if (smk_pn.mode == 2u && (e != smk_pn.off_e || cf_snd[part].pos != smk_pn.off_pos))
        smk_pn.mode = 0;
    for (i = 0; i < NELEM(SMK_PN_SND) && !(SMK_PN_SND[i].e == e && cb_streq(SMK_PN_SND[i].name, cf_snd[part].name)); i++)
        ;
    on = smk_pn.mode == 1u || (!smk_pn.mode && i < SMK_PN_AUTO && !sq_live_bass());
    if (e == ENGI_PET || smk_rd.on || cu.scr == SCR_EDIT || smk_ck.on || pnl_ctl || SMK_REMOTE() || sq_frame_trk(SQ_DRUMS) ||
        smk_sq_pats() || smk_bass)
        on = 0;
    smk_pn.gest = i < NELEM(SMK_PN_SND) ? SMK_PN_SND[i].gest : (uint8_t)SMK_G_SWELL;
    smk_pna.gest = on && SMK_PRESS() ? smk_pn.gest : 0u;
    if (on != smk_pna.on) {
        smk_pna.on = (uint8_t)on;
        cf_send_config();                        /* (the chord kept: it waits, or comes back) */
        smk_name_new = 1;
        ui.force = 1;
    }
}
static uint8_t smk_pad_hit;                      /* the pad's hit as it was read (smk_pump) */
static int smk_pn_down(uint32_t p)
{
    if (!smk_pna.on)
        return 0;
    smk_pn.id[p] = (uint8_t)smk_pn_root(p);
    cf_post(CFE_PNOTE, p, smk_pn.id[p], (int32_t)smk_pad_touch(smk_pad_hit));
    smk_ctap = 0;
    smk_ctouch = 1;
    if (smk_sheet.kind)
        smk_sheet.kind = 0, smk_pop.until = 0;
    return 1;
}
static int smk_pn_up(uint32_t p)
{
    if (!smk_pn.id[p])
        return 0;
    smk_pn.id[p] = 0;
    cf_post(CFE_PNOTE, p, 0, 0);
    return 1;
}
/* a tap: sustain on, or off; held, it is on as long as the finger stays, as a pedal */
static uint8_t smk_pad15;                        /* the sustain pad is down */
static void smk_sus_set(int on)
{
    smk_sus = (uint8_t)on;
    smk_sus_t = cu.now;
    if (cu.scr == SCR_HOME)
        smk_show("Sustain", on ? "On" : "Off", -1);
}
/* a pad's place: 0..7 a chord pad (its Top button), 8..15 a drum pad (SMK_PAD_LANE + 8) */
static uint32_t smk_pad_role(uint32_t p) { return ((p >> 3) & 1u) * 4u + (p & 3u) + ((p & 4u) ? 8u : 0u); }
/* the SEQUENCER: with the Drums open the 16 pads are the bar's steps, as they lie; on its Drums row, or while it takes
 * the drums, the drum pads play and pick theirs. 1: the pad was the sequencer's */
static int smk_sq_steps(void)                    /* the pads are the steps now */
{
    return cu.scr == SCR_SQED && squ.trk == SQ_DRUMS && !squ_rec_on();
}
/* the SEQUENCER's page while nothing is recorded: the chord pads are the patterns A .. H, in the colours of their letters
 * (0.12). A tap shows one (playing: it comes in at the next bar), as K3; one with music held and an empty one tapped: a
 * copy. On the song's page a tap adds the pattern at its end. A take gives the chord pads back, from its count-in on */
static uint8_t smk_pp, smk_pp2;                  /* the pattern pad held (+ 1); an empty one pressed very soon after it */
static uint32_t smk_pp_t;
#define SMK_PP_MS 150u                           /* two taps that overlap are two taps; longer down together: a copy */
static int smk_pp_copy(void)                     /* a pad with music is held, and there is an empty one: said on the page */
{
    return smk_pp && cu.now - smk_pp_t >= SMK_PP_MS && sq_has(smk_pp - 1u) && sq_home_free() >= 0;
}
static void smk_pp_poll(void)                    /* every frame: both still down after that time: the copy all the same */
{
    if (smk_pp2 && smk_pp && cu.now - smk_pp_t >= 2u * SMK_PP_MS && sq_has(smk_pp - 1u) && !sq_has(smk_pp2 - 1u)) {
        sq_copy_pattern(smk_pp - 1u, smk_pp2 - 1u);
        smk_pp2 = 0;
    }
}
static int smk_sq_pats(void) { return cu.scr == SCR_SQ && !sqk.on && !squ_rec_on() && !smk_rd.on && !smk_ck.on && !pnl_ctl; }
static void smk_pat_pad(uint32_t q)
{
    uint32_t from = SQ_NPAT;
    if (squ.pat == SQ_SONGPG) {
        sq_song_add(q);
        return;
    }
    if (squ.oct_down)                            /* (OCTAVE + held: the pattern shown goes there) */
        from = squ.ocpy ? squ.ofrom : squ.pat;
    else if (smk_pp && cu.now - smk_pp_t >= SMK_PP_MS)
        from = smk_pp - 1u;
    else if (smk_pp && !sq_has(q))
        smk_pp2 = (uint8_t)(q + 1u);
    if (from < SQ_NPAT && from != q && sq_has(from)) {
        squ.oct_down = squ.ocpy = 0;
        if (sq_has(q)) {                         /* (never over music) */
            char m[] = "  is not empty";
            m[0] = (char)('A' + q);
            cf_message(m);
            return;
        }
        sq_copy_pattern(from, q);
    }
    if (!smk_pp) {
        smk_pp = (uint8_t)(q + 1u);
        smk_pp_t = cu.now;
    }
    if (q != squ.pat || (cf_sn.sq_on && (cf_sn.sq_song || cf_sn.sq_pat != q)))
        sq_algo((int)q - (int)squ.pat);
}
static int smk_sq_pad(uint32_t p, uint32_t q, uint32_t vel)
{
    vel = sq_vel_near(vel);
    sq_hear_v = vel == SQV_SOFT ? 1u : vel == SQV_LOUD ? 2u : 0u;   /* (how hard: it is kept with the hit) */
    if (smk_sq_steps()) {
        sq_pat_t *pt = sq_cur();
        if (squ.d16 || q < 8u) {
            uint32_t s = squ.d16 ? p : (squ.step & ~7u) + q;
            if (s < SQ_ST(pt)) {
                uint32_t *h = &pt->hit[squ.lane][squ.bar], on = !sq_hit(*h, s);
                sq_hit_put(h, s, on ? vel : 0u);
                sq_touch();
                if (on && !cf_sn.sq_on)
                    sq_hear(pt, squ.lane);
            }
        } else {
            uint32_t l = SMK_PAD_LANE[q - 8u];
            squ.lane = (uint8_t)l;
            sq_hear(pt, l);
            if (!squ.nofr && squ.step < SQ_ST(pt)) {
                uint32_t *h = &pt->hit[l][squ.bar];
                sq_hit_put(h, squ.step, sq_hit(*h, squ.step) ? 0u : vel);
                sq_touch();
            }
        }
        sq_hear_v = 0;
        return 1;
    }
    if (q < 8u && smk_sq_pats()) {
        sq_hear_v = 0;
        smk_pat_pad(q);
        return 1;
    }
    if (q >= 8u && (sq_screen(cu.scr) || cf_sn.sq_rec != 0xFFu)) {          /* (the pattern's own kit; while it records, they go in: sqp_audition) */
        if (sq_frame_trk(SQ_DRUMS))
            squ.lane = SMK_PAD_LANE[q - 8u];
        sq_hear(sq_cur(), SMK_PAD_LANE[q - 8u]);
        sq_hear_v = 0;
        return 1;
    }
    sq_hear_v = 0;
    return 0;
}
static void tour_kick(void);
static void smk_pad_down(uint32_t p, uint32_t vel)
{
    uint32_t q = smk_pad_role(p);
    if (q == 8u)
        tour_kick();
    if (smk_rd.on) {
        smk_rd_pad(q, vel);
        return;
    }
    if (smk_pn_down(p))
        return;
    if ((cu.scr == SCR_EDIT || cu.scr == SCR_SQ) && smk_pop.list)   /* (the page's colour, the page comes back) */
        smk_pop.until = 0;
    if (cu.scr == SCR_EDIT && !smk_ck.on && q < 10u) {   /* the sound editor: the chord pads pick its section, the
                                                  * first two drum pads the sound (chords, bass) */
        ui_note_key_aged(q < 8u ? SMK_TOP_KEY[q] : q == 8u ? SMK_TOP_KEY[9] : SMK_TOP_KEY[8], 1, 0);
        return;
    }
    if (smk_sq_pad(p, q, vel))
        return;
    if (q < 8u) {
        if (smk_bass)
            return;
        smk_ctap = (uint8_t)(!smk_cdown && cs.chord.algo == CF_ALG_TOP_LOCK && cf_sn.out.buttons == 1u << q ? q + 1u : 0u);
        smk_ctap_t = cu.now;
        smk_cdown |= (uint16_t)(1u << q);
        cf_post(CFE_KEY, SMK_TOP_KEY[q], 0, 1);
        smk_ctouch = 0;
    } else if (q >= 12u && smk_pet()) {
        static uint8_t turn;                     /* (bit k: that pad's other call is next) */
        int16_t *own = &trk[CF_PART_CHORD].p[P_E0 + 1];   /* (the pad hit last is what the keys play) */
        q -= 12u;
        cf_post(CFE_DRUM, 7, (uint8_t)(q | ((turn >> q) & 1u) << 2), (int32_t)vel);
        turn ^= (uint8_t)(1u << q);
        if (*own != (int16_t)(q + 1u)) {
            *own = (int16_t)(q + 1u);
            if (cu.scr == SCR_HOME)
                smk_show("The keys play", SMK_PET[trk[CF_PART_CHORD].p[P_E0] & 1][q], -1);
        }
    } else if (q == 15u && smk_piano()) {
        smk_pad15 = 1;
        smk_sus_set(!smk_sus);
    } else {
        cf_post(CFE_DRUM, 6, SMK_PAD_LANE[q - 8u], (int32_t)(vel | dm_kit(dm_cur()) << 8));
    }
}
static void smk_pad_up(uint32_t p)
{
    uint32_t q = smk_pad_role(p);
    if (smk_pp == q + 1u)
        smk_pp = smk_pp2 = 0;
    if (smk_pp2 == q + 1u)
        smk_pp2 = 0;
    if (smk_pn_up(p))
        return;
    if (smk_rd.on) {
        smk_rd_pad(q, 0);
        return;
    }
    if (q < 8u && (smk_cdown >> q) & 1u) {
        smk_cdown &= (uint16_t)~(1u << q);
        if (smk_ctap == q + 1u && cu.now - smk_ctap_t < 600u) {   /* (the chord kept, its pad tapped: single notes) */
            if (cu.scr == SCR_HOME)
                smk_show("Chord pad", "Off", -1);
        } else {
            fm1_irq_off();
            cfc.toggle = 0;                      /* (held, or played with a key: the chord stays) */
            fm1_irq_on();
            if (cs.chord.algo == CF_ALG_TOP && !smk_ctouch && cu.now - smk_ctap_t < 600u && cu.scr == SCR_HOME)
                smk_show("Hold the pad", "CHORD: it stays", -1);
        }
        cf_post(CFE_KEY, SMK_TOP_KEY[q], 0, 0);
        smk_ctap = 0;
    }
    if (q == 15u) {
        smk_pad15 = 0;
        if (smk_sus && cu.now - smk_sus_t > 500u)
            smk_sus_set(0);
    }
}
/* what the scan queued since the last look: the pads pressed, the keys, the pads let go. So a chord pad and a key
 * that go down together make the chord, and one let go with its key does not change it */
static void smk_pump(void)
{
    int32_t ev;
    uint32_t up = 0;
    while ((ev = smk_pad_take()) >= 0) {
        uint32_t p = ((uint32_t)ev >> 8) % SMK_NPAD, vel = (uint32_t)ev & 0xFFu;
        pnl_pad(p, vel > 127u ? 127u : vel);
        cu.idle_ms = 0;
        if (pnl_ctl)
            continue;
        if (vel) {
            if ((up >> p) & 1u)
                smk_pad_up(p);
            up &= ~(1u << p);
            smk_pad_hit = (uint8_t)(vel > 127u ? 127u : vel);
            smk_pad_down(p, smk_pad_vel(smk_pad_hit));
        } else {
            up |= 1u << p;
        }
    }
    while ((ev = smk_extkey_take()) >= 0) {
        uint32_t ek = (uint32_t)ev >> 8, vel = (uint32_t)ev & 0xFFu;
        uint32_t age;
        pnl_key(ek, vel);
        cu.idle_ms = 0;
        smk_ctap = 0;
        smk_ctouch = 1;
        if (smk_sheet.kind)
            smk_sheet.kind = 0, smk_pop.until = 0;
        if (pnl_ctl)
            continue;
        if (sq_screen(cu.scr)) {                 /* (the Drums' track and the song take the FM-1's keys, F3 to G5: the
                                                  * black ones pick, the white ones are the steps. The SEQUENCER's
                                                  * Drums row does not: the keys play there as on every row) */
            int song = cu.scr == SCR_SQ && squ.pat == SQ_SONGPG, takes = song || cu.scr == SCR_SQED;
            if ((takes || !vel) && ek >= 5u && ek < 5u + CF_NKEYS && sq_key((int)ek - 5, vel != 0))
                continue;
            if (vel && takes && (song || sq_frame_trk(SQ_DRUMS)))
                continue;
        }
        age = vel ? (fm1_ticks() - fm1_in.ks_t1[ek % FM1_NKEY]) / FM1_TICKS_PER_US / 1000u : 0u;
        if (smk_rd.on) {
            if (vel)
                smk_rd_key(ek, cf_smk_velocity(vel), age);
            continue;
        }
        age -= vel ? SMK_LATE / (FS / 1000u) : 0u;   /* (cf_out.c CFE_ROOT adds it) */
        cf_post(CFE_ROOT, 48u + ek, age <= 250u ? age : 0u, vel ? 1 | (int)(cf_smk_velocity(vel) << 1) : 0);
    }
    for (; up; up &= up - 1u)
        smk_pad_up((uint32_t)__builtin_ctz(up));
}

/* ------------------------------------------------------------- sounds --- */
/* < and >, K4 (the chords' sound), K3 (the bass's): one step along the part's list; its number, as on the FM-1, and its
 * name in large letters */
/* the three kinds of sounds: 0 FM, 1 analog, 2 recorded; the colour of each is SMK_KIND_DC (cf_state.h) */
static uint32_t smk_kind(uint32_t part)
{
    return cf_snd[part].engine == ENGI_FM6 ? 0u : cf_snd[part].engine == ENGI_VA ? 1u : 2u;
}
/* the editor's colour: the page's; while its sound is being changed, the kind's of the sound */
static uint32_t smk_edit_dc(void)
{
    return smk_pop.until && smk_pop.list == 1u + cu.edit_part ? SMK_KIND_DC[smk_kind(cu.edit_part)] : (cu.page[SCR_EDIT] + 1u) & 7u;
}
static void smk_sound_show(uint32_t part)
{
    char b[20];
    if (part < 3u) {
        snd_num(cf_snd_pos(part), b);
        str_cpy(b + 3, " ", 2);
        str_cpy(b + 4, cf_snd[part].name, sizeof b - 4u);
    } else {
        b[0] = 0;                                /* (a drum kit: the list says it) */
    }
    smk_show(part > 2u ? "Drum kit" : part ? "Bass sound" : "Sound", b, -1);
    smk_pop.list = (uint8_t)(1u + part);
    if (cu.scr == SCR_HOME)
        smk_pop.until += 1300u;                  /* (the whole screen: time to read it. Over a page: only while it turns) */
}
/* the lists: 0..2 the parts' sounds; the drum kits of 3 the pattern, 4 the drum picked in it, 5 the rhythm */
enum { SMK_L_KIT = 3, SMK_L_DRUM, SMK_L_RHY };
/* where the list of sounds is on its way to the one chosen, in 1/256 of a row (cf_smkv.c smk_list_move) */
static struct { int32_t pos; uint8_t list; } smk_lst;
static uint32_t smk_list_at(uint32_t part);
static void smk_list_open(uint32_t part)
{
    if (!smk_pop.until || smk_pop.list != 1u + part) {   /* (it opens: from the sound before) */
        smk_lst.pos = (int32_t)smk_list_at(part) * 256;
        smk_lst.list = (uint8_t)(1u + part);
    }
}
/* ------------------------------------------------- PATCH sound & guest --- */
static cfk_rec_t cu_guest_rec __attribute__((section(".pool")));   /* the tweak the guest took the place of */
static cf_sref_t cu_guest_ref;                   /* the sound the guest took the place of, as what it is */

/* PATCH tap (held 0) or hold (held 1) sound, kept in cs.snd_start / cs.snd_held: byte 0 = engine + 1 (0: default),
 * byte 1 = 0x80 | user slot, 0x7F INIT, or factory preset index. Gone user slot: default again */
static void smk_patch_where(int held, uint32_t *e, uint32_t *pos)
{
    const uint8_t *b = held ? cs.snd_held : cs.snd_start;
    cf_sref_t r;
    uint32_t k = b[1], de, idx, ce, cp;
    const char *dn;
    memset(&r, 0, sizeof r);
    r.own = 1;
    r.engine = (uint8_t)(b[0] - 1u);
    r.kind = k & 0x80u ? PK_USER : k == 0x7Fu ? PK_INIT : PK_FACTORY;
    if (r.kind == PK_USER) {
        char nm[13];
        r.slot = (uint8_t)(k & 0x7Fu);
        if (r.slot < UP_SLOTS && up_used(r.slot) && up_rec(r.slot)->engine == r.engine) {
            up_name(r.slot, nm);
            r.nck = cfps_nck(nm);
        }
    } else {
        r.fk = (uint8_t)k;
    }
    if (b[0] && b[0] <= NENGINES && (r.kind != PK_FACTORY || k < ENGINES[r.engine]->npresets) &&
        cfps_ref_where(&r, e, pos)) {
        idx = cf_snd_index(CF_PART_CHORD, *e, *pos);
        if (idx < cf_snd_count(CF_PART_CHORD)) {
            cf_snd_at(CF_PART_CHORD, idx, &ce, &cp);
            if (ce == *e && cp == *pos)
                return;
        }
    }
    de = held ? ENGI_FM6 : ENGI_PET;
    dn = held ? "SYNC LEAD" : "GRAND PIANO";
    *e = de;
    *pos = 0;
    for (k = 0; k < ENGINES[de]->npresets; k++)
        if (cb_streq(ENGINES[de]->presets[k].name, dn))
            *pos = pool_pos_factory(de, k);
}
static void smk_patch_step(int held, int32_t d)
{
    int32_t n = (int32_t)cf_snd_count(CF_PART_CHORD);
    uint32_t e, pos;
    cf_snd_t m;
    uint8_t *b = held ? cs.snd_held : cs.snd_start;
    if (n <= 0)
        return;
    smk_patch_where(held, &e, &pos);
    cf_snd_at(CF_PART_CHORD, (uint32_t)((((int32_t)cf_snd_index(CF_PART_CHORD, e, pos) + d) % n + n) % n), &e, &pos);
    cf_snd_meta(e, pos, &m);
    b[0] = (uint8_t)(e + 1u);
    b[1] = m.kind == PK_USER ? (uint8_t)(0x80u | m.slot) : m.kind == PK_FACTORY ? m.fk : 0x7Fu;
}
static const char *smk_patch_name(int held)
{
    static cf_snd_t m;
    uint32_t e, pos;
    smk_patch_where(held, &e, &pos);
    cf_snd_meta(e, pos, &m);
    return m.name;
}
static void smk_guest_clear(void) { memset(&cu_guest, 0, sizeof cu_guest); }
static void smk_guest_tweak(void)                /* the earlier sound is back: restore its unsaved tweak */
{
    const cfk_rec_t *r = &cu_guest_rec;
    track_t *t = &trk[CF_PART_CHORD];
    const eng_deep_t *d = cfk_deep(t);
    cu.edited[CF_PART_CHORD] = cu_guest.edited;
    if (cu_guest.kept && r->blen == (d ? d->blob_size : 0u)) {
        uint32_t i, st;
        fm1_irq_off();
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept(i) && i != P_GLIDE)
                t->p[i] = r->p[i];
        fm1_irq_on();
        if (d)
            d->blob_set(t, r->blob);
        cfk_on[CF_PART_CHORD] = 1;
        cfk_gen[CF_PART_CHORD] = cf_snd_gen[CF_PART_CHORD];
        for (st = 0; st < CFK_NST; st++)         /* (do not drop the restored tweak if a drop was still pending) */
            if (cfk_st[st].drop && cfk_st[st].part == CF_PART_CHORD && cfk_st[st].pat1 == cfk_own[CF_PART_CHORD])
                cfk_st[st].drop = 0, cfk_st[st].saved = 0;
    }
}
static void smk_guest_keep(void)                 /* scrolling, editor, SAVE, sequencer or round: guest becomes chosen */
{
    if (!cu_guest.on)
        return;
    cu_guest.on = 0;
    ui_snd_heard(CF_PART_CHORD);
    cu_guest.away = cfk_own[CF_PART_CHORD] == cu_guest.own;
    if (cs.env_link)
        cf_env_follow();
}
static void smk_guest_in(void)
{
    uint32_t e, pos;
    sq_snd_poll();
    smk_patch_where(1, &e, &pos);
    if (cf_snd[CF_PART_CHORD].engine == e && cf_snd[CF_PART_CHORD].pos == pos) {
        smk_show(cf_snd[CF_PART_CHORD].name, "Already chosen", -1);
        return;
    }
    cu_guest.kept = 0;
    if (cfk_edited(CF_PART_CHORD)) {             /* keep its tweak in RAM and flush to its store if not there yet */
        int s;
        cfk_build(CF_PART_CHORD, &cfk_rec);
        cu_guest_rec = cfk_rec;
        cu_guest.kept = 1;
        if (!cr_safe && !cfs_restore_lock && (s = cfk_store_for(CF_PART_CHORD)) >= 0 && cfk_rec.check != cfk_st[s].saved)
            (void)cfk_write((uint32_t)s, &cfk_rec, ST_NOERASE);
    }
    cu_guest.edited = cu.edited[CF_PART_CHORD];
    cu_guest.was_e = cf_snd[CF_PART_CHORD].engine;
    cu_guest.was_pos = cf_snd[CF_PART_CHORD].pos;
    cu_guest.own = cfk_own[CF_PART_CHORD];
    cu_guest.away = 0;
    cfps_ref_of(&cu_guest_ref, &cf_snd[CF_PART_CHORD]);
    cu_guest.e = (uint8_t)e;
    cu_guest.pos = (uint16_t)pos;
    fm1_irq_off();
    cf_stage[CF_PART_CHORD].ready = 0;
    cu_guest.on = 1;
    fm1_irq_on();
    sq_snd_poll();
    cu.edited[CF_PART_CHORD] = 0;
    smk_show(cf_snd[CF_PART_CHORD].name, "Hold PATCH: back", -1);
}
static void smk_guest_out(void)
{
    cf_snd_t *n = &cf_snd[CF_PART_CHORD];
    cu_guest.on = 0;
    cu_guest.back = 1;
    sq_snd_poll();
    cu_guest.back = 0;
    if (cfk_own[CF_PART_CHORD] == cu_guest.own && n->engine == cu_guest.was_e && n->pos == cu_guest.was_pos)
        smk_guest_tweak();
    if (cs.env_link)
        cf_env_follow();
    smk_show("Back", n->name, -1);
}
static int smk_guest_return(void)                /* back to the sound from before the guest (0 if gone) */
{
    uint32_t e, pos;
    if (!cfps_ref_where(&cu_guest_ref, &e, &pos))
        return 0;
    cf_pool_load(CF_PART_CHORD, e, pos);
    ui_snd_heard(CF_PART_CHORD);
    smk_guest_tweak();
    if (cs.env_link)
        cf_env_follow();
    smk_show("Back", cf_snd[CF_PART_CHORD].name, -1);
    return 1;
}
static void smk_guest_toggle(void)
{
    if (cu.scr != SCR_HOME) {
        ui_open(SCR_HOME);
        cu.scr = SCR_HOME;
        smk_name_new = 1;
        ui.force = 1;
    }
    if (sqk.on || cf_sn.sq_rec != 0xFFu) {
        smk_show("First stop REC", "press SEQ REC", -1);
        return;
    }
    if (cu_guest.on) {
        smk_guest_out();
    } else if (cu_guest.away) {
        cu_guest.away = 0;
        if (!smk_guest_return())
            smk_guest_in();
    } else {
        smk_guest_in();
    }
}

static void smk_sound_turn(uint32_t part, int d)
{
    if (part == CF_PART_CHORD && cu_guest.on)
        smk_guest_keep();
    smk_list_open(part);
    cf_snd_step(part, d);
    ui_snd_heard(part);
    smk_sound_show(part);
}

/* --------------------------------------------------------- start state --- */
static uint8_t smk_seq_last;                     /* a pattern played last, not a rhythm: SEQ PLAY plays it again */
static void smk_arp_set(int on)
{
    cu.arp_on = (uint8_t)(on != 0);
    cf_send_config();
}
static void smk_home(void)                       /* the main screen, the settings to the audio side */
{
    uint32_t i;
    for (i = 0; i < SCR_N; i++)
        if (i != SCR_GLO)                        /* (GLOBE opens where it was left) */
            cu.page[i] = 0;
    cu.edit_part = CF_PART_CHORD;
    cu.pop = POP_NONE;
    smk_pop.until = 0;
    cfr.arm = cfr.fin = 0;
    cu.save_hold = 0;
    smk_ck.on = 0;
    ui_open(SCR_HOME);
    cu.scr = SCR_HOME;
    smk_name_new = 1;
    cu_spell_update();
    cf_send_metro();
    cf_send_config();
    ui.force = 1;
}
/* PATCH, and the first start: the piano, no arpeggio, no rhythm, no loop, nothing kept, the main screen, C major. The
 * rhythm chosen, K1's volume and the modulation wheel's job stay */
static void smk_start(void)
{
    cf_set_t d;
    uint32_t e, pos;
    smk_guest_clear();
    smk_rd_out();
    smk_seq_last = 0;
    cs_defaults(&d);
    if (sqk.on)
        sq_home_end(1);
    cf_post(CFE_PANIC, 0, 0, 0);                 /* (every note, the rhythm and the loop) */
    cf_post(CFE_TRANSPORT, 0, 0, 0);
    smk_repeat = 0;
    smk_bass = 0;
    smk_sus = 0;
    smk_pn.mode = 0;
    smk_long.btn = 0;
    smk_cdown = 0;
    smk_kbank = smk_fbank = 0;
    cs.chord.algo = CF_ALG_TOP;
    cs.chord.quantize = CF_Q_OFF;
    cs.chord.octave = 0;
    cs.chord.tonic = d.chord.tonic;              /* (the scale too: SCALE pressed by chance is C major again) */
    cs.chord.scale = d.chord.scale;
    cf_chord_smk_forms(&cs.chord);
    cs.arp = d.arp;
    cu.arp_on = 0;
    cs.retrig = CF_RT_STRIKE;
    cs.seq_hint = (uint8_t)((cs.seq_hint & 0xC0u) | CF_VOICE_SLIDE);   /* (REGISTER Root; LOUDNESS stays) */
    cf_voicing_steps = 0;
    cs.glide_always = 1;                         /* (a chord played after a pause glides too) */
    cs.env_link = 0;
    cu.env_tgt = 1;
    cs.bass_on = 1;
    cs.bass_oct = 0;
    cs.octaver = 0;
    /* a little under the FM-1's 104, 96, 104: with hand drums over the rhythm the limiter took up to 9 dB off the
     * chord at each hit; so it stays under 2 dB in normal playing (tests/smk_panel_test.py t_mix) */
    cs.level_chord = 96;
    cs.bass_level = 88;
    cs.level_layer = d.level_layer;
    cs.level_drums = 96;
    cs.fx = d.fx;
    smk_fx_mask = 0;
    smk_fx_four();
    fm1_irq_off();
    cfc.last = 0;                                /* (no chord for CHORD to bring back) */
    fm1_irq_on();
    if (cs.notes_in == CF_NI_KEYS)
        cs.notes_in = CF_NI_ROOTS;               /* (an outside keyboard plays as this one's keys do) */
    cs.beats = 4;
    smk_tempo_set = 0;
    dm_view = 0xFF;
    if (!cf_sn.ext_clock)
        cs.bpm = DM_RHY[dm_cur()].bpm;
    smk_patch_where(0, &e, &pos);
    cf_pool_load(CF_PART_CHORD, e, pos);
    smk_glide_put(&cf_snd[CF_PART_CHORD], 0);    /* (the start: no Glide; every other sound keeps its own) */
    trk[CF_PART_CHORD].p[P_GLIDE] = 0;
    ui_snd_heard(CF_PART_CHORD);
    cf_snd_find(CF_PART_BASS, ENGI_VA, "DEEP SUB");
    ui_snd_heard(CF_PART_BASS);
    smk_home();
}
/* power-on: all as it was left (cs, the sounds and their edits: cf_ui_init). What cs has no place for goes in two of its
 * fields that this unit does not use: glide_ms, tagged (a record without the tag, 0.9.4's or older: the first start), and
 * at_levels, the chord pads kept. The rhythm and a loop never start by themselves; the volume: cf_settings.c */
#define SMK_KEPT 0x8000u                         /* (over an older version's 2000: it takes its default, 0) */
static void smk_keep(void)                       /* cf_settings.c, before it looks for a change */
{
    int arp = cu.arp_on, sus = smk_sus && cu.now - smk_sus_t > 1000u && !smk_pad15;
    cs.glide_ms = (uint16_t)(SMK_KEPT | (cf_voicing_steps & 31) | smk_mod_to << 5 | (arp != 0) << 8 | sus << 9 | 1 << 10 |
                              (smk_pads + 5u - SMK_PADS_DEF) % 5u << 11 | (smk_pn.mode == 1u) << 14);   /* (0, an older record: the default) */
    cs.at_levels = (uint8_t)cfc.last;
}
static void tour_first(void);
static void smk_init(void)                       /* power-on, after the settings and the sounds */
{
    uint32_t k = cs.glide_ms;
    cu.page[SCR_GLO] = smk_glo_pg & 7u;
    smk_pad_map = SMK_PADS_OWN;
    smk_press_on = SMK_PRESS();
    pnl_init();
    if (!cfs_loaded || !(k & SMK_KEPT)) {
        smk_start();
        if (!cfs_loaded)
            tour_first();
        return;
    }
    cf_voicing_steps = (int8_t)clampi((int)((k & 31u) ^ 16u) - 16, -12, 12);
    smk_mod_to = (uint8_t)((k >> 5 & 7u) % SMK_MOD_N);
    cu.arp_on = k >> 8 & 1u;
    smk_sus = k >> 9 & 1u;
    smk_pn.mode = k >> 14 & 1u;
    smk_pads = (uint8_t)(((k >> 11 & 7u) + SMK_PADS_DEF) % 5u);
    if (!(k >> 10 & 1u)) {                       /* (kept by 0.9.5: the filter and the chorus stay on their faders) */
        smk_fx_four();
        cf_fx_apply(&cs.fx);
    }
    smk_tempo_set = cs.bpm != DM_RHY[dm_cur()].bpm;
    dm_view = 0xFF;
    cf_chord_smk_forms(&cs.chord);
    fm1_irq_off();
    cfc.cfg.algo = CF_ALG_TOP;                   /* (the config sent below locks the pads kept: cf_chord_config) */
    cfc.last = cs.at_levels;
    fm1_irq_on();
    smk_home();
}

/* ------------------------------------------------------------- buttons --- */
static void smk_scale_name(char *b, uint32_t n)
{
    kpc(b, cs.chord.tonic);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), CF_SCALES[cs.chord.scale].name, n - str_len(b));
}
static const char *smk_type_name(void)           /* the chord type kept, or held */
{
    static char b[12];
    uint32_t i, m = cf_sn.out.buttons;
    static const char *const NM[8] = {"DIM", "MIN", "MAJ", "SUS", "6", "m7", "M7", "9"};
    b[0] = 0;
    for (i = 0; i < 8u; i++)
        if ((m >> i) & 1u) {
            if (b[0])
                str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), NM[i], (uint32_t)(sizeof b - str_len(b)));
        }
    return b;
}
static void smk_play(void)                       /* SEQ PLAY: the rhythm on; or all that plays off */
{
    if (sqk.on) {                                /* (recording: it ends, and all stops) */
        sq_home_end(0);
        cf_post(CFE_SEQ, 0, 0, 0);
        smk_show("Pattern", "Off", -1);
        return;
    }
    if (dm_stop_all()) {
        smk_show(smk_seq_last ? "Pattern" : "Rhythm", "Off", -1);
        return;
    }
    if (smk_seq_last && sqk.last < SQ_NPAT && sq_has(sqk.last)) {
        char b[2] = {(char)('A' + sqk.last), 0};
        cf_post(CFE_SEQ, 1, sqk.last, 0);
        smk_show("Pattern", b, -1);
        return;
    }
    dmr.last = 1;
    dm_sig_for(dm_cur());
    dm_play(dm_cur());
    smk_show("Rhythm", DM_RHY[dm_cur()].name, -1);
}
/* SEQ REC on the main screen: the round. A phrase the SEQUENCER still records: it ends first, and plays */
static void smk_rec(void)
{
    if (sqk.on) {
        sq_home_end(0);
    } else if (cf_sn.sq_rec != 0xFFu) {
        cf_post(CFE_SEQ, 5, 0, 0);
    } else {
        smk_rd_in();
        smk_show("Round", "Press any key", -1);
    }
}
/* BT: the controller mode on or off. On: what plays ends (the notes in their own release), the rhythm, the loop and a
 * take too; the settings stay, so BT again leads back to the same sound. The panel's side: cf_smkp.c pnl_switch */
static void smk_quiet(void)                      /* all that plays ends, the main screen */
{
    smk_rd_out();
    if (sqk.on)
        sq_home_end(1);
    cf_xnotes_up_all();
    if (smk_repeat)
        smk_rep_set(0);
    if (smk_bass) {
        smk_bass = 0;
        cf_send_config();
    }
    cf_post(CFE_PANIC, 0, 0, 0);
    cf_post(CFE_TRANSPORT, 0, 0, 0);
    smk_cdown = 0;
    cfp_sus = 0;
    smk_pop.until = 0;
    cu.pop = POP_NONE;
    cfr.arm = cfr.fin = 0;
    cu.save_hold = 0;
    ui_open(SCR_HOME);
    cu.scr = SCR_HOME;
    smk_name_new = 1;
    smk_long.btn = 0;
}
static void smk_ctl_set(int on)
{
    if (on)
        smk_quiet();
    smk_long.btn = 0;
    smk_master_hold = (uint8_t)on;
    pnl_switch(on);
    ui.force = 1;
}
static void smk_ctl_input(uint32_t pressed)      /* the controller's buttons and knobs (pnl_buttons sent them) */
{
    uint32_t i;
    if ((pressed >> SMK_BTN_PATCH) & 1u) {
        smk_ctl_set(0);
        smk_start();
        smk_show("Start", cf_snd[0].name, -1);
        return;
    }
    if ((pressed >> SMK_BTN_BT) & 1u) {
        smk_ctl_set(0);
        smk_show("Controller", "Off", -1);
        return;
    }
    if ((pressed >> SMK_BTN_OCT_DN) & 1u)
        pnl.oct = (int8_t)clampi(pnl.oct - 1, -3, 3);
    if ((pressed >> SMK_BTN_OCT_UP) & 1u)
        pnl.oct = (int8_t)clampi(pnl.oct + 1, -3, 3);
    for (i = 1; i < FM1_NENC; i++)
        if (smk_enc_take(i))
            cu.idle_ms = 0;
    if (pressed)
        cu.idle_ms = 0;
}
static void smk_page_or(uint32_t scr) { ui_open(cu.scr == scr ? SCR_HOME : scr); }

#include "cf_smkx.c"                             /* the surprise */

#include "cf_smkt.c"                             /* the first steps */
static void tour_kick(void) { tour.kick = 1; }
static void tour_first(void)                     /* a keyboard that has never had Coral37 */
{
    uint32_t i, n = 0;
    for (i = 0; i < SQ_NPAT; i++)
        n += sq_has(i) != 0;
    if (!n && !tour.never && !cr_safe)
        tour_go(1);
}

/* both the keyboard and the browser to the same state (follow begin): ends what sounds and plays, leaves the check
 * and any open list or menu, resets what is not kept in cs, and goes home. Changes no setting, sound or pattern */
static void smk_same(void)
{
    if (pnl_ctl)
        smk_ctl_set(0);
    if (cu_guest.on)
        smk_guest_out();                         /* (the sound that is kept, not its guest) */
    smk_guest_clear();
    smk_quiet();
    smk_kbank = smk_fbank = 0;
    rnd.dsix = 0;
    smk_repeat = 0;
    smk_rep_t = 0;
    smk_seq_last = 0;
    smk_fx_mask = 0;
    smk_ctap = smk_ctouch = smk_pad15 = 0;
    smk_pp = smk_pp2 = 0;
    smk_para.t = 0;
    smk_para.used = 0;
    smk_sheet.kind = 0;
    smk_pop.list = 0;
    smk_mod_new = 0;
    if (smk_pn.mode == 2u)
        smk_pn.mode = 0;
    memset(smk_pn.id, 0, sizeof smk_pn.id);
    dm_view = 0xFF;
    smk_tempo_set = cs.bpm != DM_RHY[dm_cur()].bpm;
    cu.fx_pos = cu.edit_sec = cu.sel_btn = 0;
    squ.pat = squ.trk = squ.bar = squ.arps = squ.d16 = 0;
    squ.sel_down = squ.writing = squ.nofr = squ.oct_down = squ.ocpy = 0;
    tour.step = 0;
    cu.page[SCR_GLO] = 0;
    smk_home();
    smk_pn_poll();
}
/* where the firmware is: screen, chord sound, bass sound, tempo, state bits (0x75 and desk_state's "at") */
static void smk_at(int o[5])
{
    o[0] = cu.scr;
    o[1] = (int)cf_snd_pos(CF_PART_CHORD);
    o[2] = (int)cf_snd_pos(CF_PART_BASS);
    o[3] = cs.bpm;
    o[4] = (cf_sn.sq_on ? 1 : 0) | (cf_sn.dm_on ? 2 : 0) | (smk_rd.on ? 4 : 0) | (pnl_ctl ? 8 : 0);
}

/* the rhythm page and the SEQUENCER: their buttons as on the FM-1 (cf_ui.c ui_button), by this unit's names: PARA is
 * EDIT, SCALE is SEL, GLOBE the help. SEQ: the SEQUENCER, then the rhythms, then home; from a track back to it */
static int smk_sq_button(uint32_t id)            /* 1: taken */
{
    static const struct { uint8_t id, b; } T[] = {
        {SMK_BTN_PARA, B_EDIT}, {SMK_BTN_SCALE, B_SCL}, {SMK_BTN_GLOBE, B_GLO}, {SMK_BTN_PLAY, B_PLAY}, {SMK_BTN_REC, B_REC},
        {SMK_BTN_OCT_DN, B_OCTDN}, {SMK_BTN_OCT_UP, B_OCTUP}, {SMK_BTN_ARP, B_ARP}, {SMK_BTN_FX, B_FX}};
    uint32_t i;
    if (cu.scr != SCR_DRUM && !sq_screen(cu.scr))
        return 0;
    if (id == SMK_BTN_SEQ) {
        ui_open(cu.scr == SCR_SQ ? SCR_DRUM : cu.scr == SCR_DRUM ? SCR_HOME : SCR_SQ);
        return 1;
    }
    if (id == SMK_BTN_ARP && sq_screen(cu.scr)) {   /* the track's arpeggio: a tap on, off; held its settings */
        if (squ.arps) {
            squ.arps = 0;
        } else if (!sq_arps_at()) {
            cf_message("ARP: for Chords\nand for Layer");
        } else {
            sq_arp_toggle();
            smk_long.btn = SMK_BTN_ARP + 1u;
            smk_long.fired = 0;
            smk_long.t = cu.now;
        }
        return 1;
    }
    if (id == SMK_BTN_PARA && cu.scr == SCR_SQED) {   /* (a tap: back, smk_poll; held it moves a chord) */
        smk_para.t = cu.now ? cu.now : 1u;
        smk_para.used = 0;
    }
    for (i = 0; i < NELEM(T); i++)
        if (T[i].id == id) {
            ui_button(T[i].b);
            return 1;
        }
    if (id == SMK_BTN_REPEAT) {
        if (cu.scr == SCR_SQ)
            smk_surprise();
        else if (smk_sq_steps()) {
            squ.d16 ^= 1u;
            cf_message(squ.d16 ? "16 steps on the pads" : "8 steps, and drums to play");
        }
        return 1;
    }
    return 0;
}
static void smk_button(uint32_t id)
{
    char b[24];
    int d = id == SMK_BTN_RIGHT || id == SMK_BTN_OCT_UP ? 1 : -1;
    if (cfr.go)                                  /* (erasing: no button any more) */
        return;
    if (cf_reset_page() && id == SMK_BTN_PARA) {
        cf_reset_save();
        return;
    }
    if (cfr.fin) {                               /* (the last question: any other button says no) */
        cfr.fin = cfr.arm = 0;
        cf_message("Reset cancelled");
        return;
    }
    if (id == SMK_BTN_PATCH)
        tour.step = 0;
    smk_pop.until = 0;                           /* (the message of the control before) */
    smk_sheet.kind = 0;
    if (smk_sq_button(id) || (smk_rd.on && smk_rd_button(id)))
        return;
    smk_long.btn = (uint8_t)(id + 1u);
    smk_long.fired = 0;
    smk_long.t = cu.now;
    switch (id) {
    case SMK_BTN_KNOB_BANK:
        smk_kbank ^= 1u;
        smk_show("Knobs", smk_kbank ? "Second set" : "First set", -1);
        smk_sheet.kind = 1;
        smk_sheet_at(1, 0);
        smk_pop.until = smk_sheet.until;
        break;
    case SMK_BTN_FADER_BANK:
        smk_fbank = smk_fbank == 2u ? 0u : smk_fbank == 1u || smk_fx_count() < 5u ? 2u : 1u;
        smk_show("Faders", smk_fbank == 2u ? "Volumes" : smk_fbank ? "Effects 5, 6" : "Effects", -1);
        smk_sheet.kind = 2;
        smk_sheet_at(2, 0);
        smk_pop.until = smk_sheet.until;
        break;
    case SMK_BTN_LEFT:
    case SMK_BTN_RIGHT:
        if (cu.scr == SCR_HOME)
            smk_sound_turn(smk_bass ? CF_PART_BASS : CF_PART_CHORD, d);
        else {
            if (cu.scr == SCR_SQED && squ.trk == SQ_DRUMS && !dm_holding() && cf_sn.sq_on && cf_sn.sq_pat == squ.pat)
                squ.nofr = 0;
            ui_select(d);
        }
        break;
    case SMK_BTN_OCT_DN:
    case SMK_BTN_OCT_UP:
        if (id == SMK_BTN_OCT_DN)
            smk_long.oct = cs.chord.octave;
        cs.chord.octave = (int8_t)clampi(cs.chord.octave + d, -3, 3);
        cf_send_config();
        smk_show_n("Octave", cs.chord.octave, 0, -1);
        break;
    case SMK_BTN_ARP:
        if (cu.scr == SCR_ARP) {
            ui_open(SCR_HOME);
            smk_long.btn = 0;
        } else {
            smk_arp_set(!cu.arp_on);
            smk_show("Arpeggio", cu.arp_on ? CF_ARP_NAME[cs.arp.mode % CF_ARP_NMODES] : "Off", -1);
        }
        break;
    case SMK_BTN_REPEAT:                         /* pulsing chords, rolling drums: a tap on, off; held: while it is down */
        smk_rep_set(!smk_repeat);
        smk_show("Note repeat", smk_repeat ? "On" : "Off", -1);
        break;
    case SMK_BTN_SCALE:
        cs.chord.quantize = cs.chord.quantize == CF_Q_OFF ? CF_Q_BASIC : CF_Q_OFF;
        cu_spell_update();
        cf_send_config();
        smk_scale_name(b, sizeof b);
        smk_show("Scale", cs.chord.quantize == CF_Q_OFF ? "Off" : b, -1);
        break;
    case SMK_BTN_CHORD:
        smk_pn.algo = cs.chord.algo;
        if (smk_pna.on) {                        /* (the pads play notes: chords and drums again) */
            smk_pn.mode = 2;
            smk_pn.off_e = cf_snd[sq_live_part()].engine;
            smk_pn.off_pos = (uint16_t)cf_snd[sq_live_part()].pos;
            smk_pn_poll();
            smk_show("Pads", "Chords, drums", -1);
            break;
        }
        cs.chord.algo = cs.chord.algo == CF_ALG_TOP ? CF_ALG_TOP_LOCK : CF_ALG_TOP;
        cf_send_config();
        smk_show("Chord pads", cs.chord.algo == CF_ALG_TOP ? "While held" : "They stay", -1);
        smk_name_new = 1;                        /* (the sheet of the pads, until a key plays) */
        break;
    case SMK_BTN_GLOBE: ui_open(SCR_GLO); break;
    case SMK_BTN_BT: smk_ctl_set(1); break;
    case SMK_BTN_PATCH:                          /* (tap on release: start; held 0.6 s: guest, smk_long_press) */
        if (smk_rd.on || sq_screen(cu.scr)) {
            smk_start();
            smk_show("Start", cf_snd[0].name, -1);
            smk_long.btn = 0;
        }
        break;
    case SMK_BTN_PARA:
        if (cu.scr == SCR_SAVE) {                /* (held 1 s it saves, a tap goes back: cf_save_poll) */
            cu.save_hold = cu.now ? cu.now : 1u;
            smk_long.btn = 0;
        } else if (cu.scr == SCR_GLO && cu.page[SCR_GLO] == SMK_GLO_CHECK) {
            memset(&smk_ck, 0, sizeof smk_ck);
            smk_ck.on = 1;
            smk_long.btn = 0;
            ui.force = 1;
        } else if (cf_snd[CF_PART_CHORD].engine == ENGI_PET && cu.scr != SCR_EDIT) {
            smk_show("No editor", "for this sound", -1);
        } else {
            smk_page_or(SCR_EDIT);
        }
        break;
    case SMK_BTN_FX: smk_page_or(SCR_FX); break;
    case SMK_BTN_SEQ: ui_open(SCR_SQ); break;
    case SMK_BTN_PLAY: smk_play(); break;
    case SMK_BTN_REC: smk_rec(); break;
    default: break;
    }
}
/* a button held 0.6 s: what its press did is taken back and its page opens */
static void smk_long_press(uint32_t id)
{
    if (id == SMK_BTN_ARP && sq_screen(cu.scr)) {   /* (its four settings on the knobs, and it is on) */
        if (sq_arps_at() && !sq_keys_arp())
            sq_arp_toggle();
        cu.pop = POP_NONE;
        squ.arps = sq_arps_at() != 0;
        ui.force = 1;
        return;
    }
    if (id == SMK_BTN_ARP) {
        smk_arp_set(!cu.arp_on);
        ui_open(SCR_ARP);
    } else if (id == SMK_BTN_FX) {               /* (every effect off, or on again) */
        if (cs.fx.on)
            smk_fx_mask = cs.fx.on;
        cs.fx.on = cs.fx.on ? 0u : smk_fx_mask ? smk_fx_mask : (uint8_t)SMK_FX_FOUR;
        cf_fx_apply(&cs.fx);
        ui_open(SCR_HOME);
        cu.scr = SCR_HOME;
        smk_show("All effects", cs.fx.on ? "On" : "Off", -1);
        return;
    } else if (id == SMK_BTN_CHORD) {            /* the sound on the pads; the piano's and the animals' have their own */
        cs.chord.algo = smk_pn.algo;
        if (cf_snd[sq_live_part()].engine == ENGI_PET) {
            smk_pn.mode = 0;
            if (cu_guest.on)
                smk_guest_keep();
            cf_snd_find(CF_PART_CHORD, ENGI_FM6, "VIBRAPHONE");
            ui_snd_heard(CF_PART_CHORD);
            cf_send_config();
            smk_pn_poll();
            smk_sound_show(CF_PART_CHORD);
            return;
        }
        smk_pn.mode = 1;
        cf_send_config();
        smk_pn_poll();
        smk_show("Pads", "Notes", -1);
        return;
    } else if (id == SMK_BTN_PATCH) {
        smk_guest_toggle();
        return;
    } else if (id == SMK_BTN_PARA && (cu.scr == SCR_EDIT || cu.scr == SCR_HOME)) {
        cf_save_open();
    } else if (id == SMK_BTN_OCT_DN && cu.scr == SCR_HOME && !smk_rd.on && !smk_ck.on && !pnl_ctl && !SMK_REMOTE()) {
        cs.chord.octave = smk_long.oct;
        smk_bass ^= 1u;
        cf_send_config();
        smk_name_new = 1;
        smk_show("Bass alone", smk_bass ? "On" : "Off", -1);
        return;
    } else if (id == SMK_BTN_GLOBE) {
        tour_hold();
    } else {
        return;
    }
    smk_pop.until = 0;
}
static void smk_poll(void)                       /* every frame: the buttons that are held */
{
    if (cs.fx.on)
        smk_fx_mask = 0;
    if (smk_fbank == 1u && smk_fx_count() < 5u)
        smk_fbank = 0;
    smk_seq_last = (uint8_t)(cf_sn.sq_on ? 1 : cf_sn.dm_on ? 0 : smk_seq_last);
    if (smk_rep_t && !((fm1_in.buttons >> SMK_BTN_REPEAT) & 1u)) {
        if (cu.now - smk_rep_t >= 400u)
            smk_rep_set(0);
        smk_rep_t = 0;
    }
    if (!sq_arps_at())
        squ.arps = 0;
    if (!smk_sq_pats())
        smk_pp = smk_pp2 = 0;
    smk_pp_poll();
    sx_poll();
    tour_poll();
    if (smk_para.t) {
        smk_para.used |= squ.mv | dmh.moved;
        if (cu.scr != SCR_SQED) {
            smk_para.t = 0;
        } else if (!((fm1_in.buttons >> SMK_BTN_PARA) & 1u)) {
            if (!smk_para.used && cu.now - smk_para.t < 600u) {
                ui_open(SCR_SQ);
                cu.pop = POP_NONE;
            }
            smk_para.t = 0;
        }
    }
    smk_roll.kit = (uint8_t)dm_kit(dm_cur());
    smk_pn_poll();
    smk_roll.on = !smk_repeat || smk_pna.on || smk_rd.on || sq_screen(cu.scr) || cu.scr == SCR_EDIT || pnl_ctl ? 0u : smk_pet() ? 0x0Fu : smk_piano() ? 0x7Fu : 0xFFu;
    if (cu_guest.away && cfk_own[CF_PART_CHORD] != cu_guest.own)
        cu_guest.away = 0;
    if (smk_long.btn) {
        if (!((fm1_in.buttons >> (smk_long.btn - 1u)) & 1u)) {
            if (smk_long.btn == SMK_BTN_PATCH + 1u && !smk_long.fired) {
                smk_start();
                smk_show("Start", cf_snd[0].name, -1);
            }
            smk_long.btn = 0;
        } else if (!smk_long.fired && cu.now - smk_long.t >= (smk_long.btn == SMK_BTN_GLOBE + 1u ? 1000u : 600u)) {
            smk_long.fired = 1;
            smk_long_press(smk_long.btn - 1u);
        }
    }
    if (smk_pop.until && (int32_t)(cu.now - smk_pop.until) >= 0)
        smk_pop.until = 0;
    if (smk_sheet.kind && ((int32_t)(cu.now - smk_sheet.until) >= 0 || cu.scr != SCR_HOME))
        smk_sheet.kind = 0;
}

/* --------------------------------------------------------------- knobs --- */
static void smk_env_turn(int k, const char *name, int d)
{
    char b[14];
    cf_env_step(CF_PART_CHORD, k, d);
    cf_edited(CF_PART_CHORD);
    cf_env_fmt(b, k, cf_env_get(CF_PART_CHORD, k));
    smk_show(name, b, -1);
}
static void smk_glide_turn(int d)
{
    /* (the steps of HOME's GLIDE on the FM-1, cf_ui.c ui_knob_turn: about a quarter more each; ten coarse ones, 0.6 to
     * 0.9.4, were missed: "the finer glide control was good"; cf_dmui.c SMK_GS) */
    int g = trk[CF_PART_CHORD].p[P_GLIDE], i = 0;
    while (i + 1 < (int)NELEM(SMK_GS) && SMK_GS[i + 1] <= g)
        i++;
    if (d < 0 && SMK_GS[i] < g)
        i++;
    g = SMK_GS[clampi(i + d, 0, (int)NELEM(SMK_GS) - 1)];
    fm1_irq_off();
    trk[CF_PART_CHORD].p[P_GLIDE] = (int16_t)g;
    fm1_irq_on();
    smk_glide_put(&cf_snd[CF_PART_CHORD], g);    /* (kept with the sound) */
    if (g)
        smk_show_n("Glide", (int)cfp_glide_ms(), " ms", g * 2);
    else
        smk_show("Glide", "Off", 0);
}
/* another sound while the editor is open: the recordings are left out, they have no values; the page stays the one that was
 * picked, also over a sound that has fewer */
static void smk_edit_sound(uint32_t part, int d)
{
    static uint8_t want, shown;
    uint32_t i;
    if (cu.page[SCR_EDIT] != shown)
        want = cu.page[SCR_EDIT];
    smk_sound_turn(part, d);
    for (i = 0; i < 8u && !cfe_fm6(part) && !cfe_va(part); i++)
        smk_sound_turn(part, d > 0 ? 1 : -1);
    shown = cu.page[SCR_EDIT] = (uint8_t)clampi(want, 0, (int)screen_pages(SCR_EDIT) - 1);
}
static void smk_row_sound(int d)                 /* the SEQUENCER: the sound of the row marked, its kit */
{
    uint32_t l = squ.trk == SQ_DRUMS ? SMK_L_KIT : squ.trk == SQ_LAYER ? CF_PART_LAYER : squ.trk == SQ_BASS ? CF_PART_BASS : CF_PART_CHORD;
    if (l == SMK_L_KIT && sq_empty(sq_cur())) {
        smk_show("Drum kit", "Record first", -1);
        return;
    }
    smk_list_open(l);
    if (l == SMK_L_KIT)
        sq_kit_turn(sq_cur(), d);
    else
        sq_snd_turn(squ.pat, l, d);
    smk_sound_show(l);
}
static void smk_knob(uint32_t kn, int d)         /* K2..K8 (kn 2..8) turned d clicks */
{
    char b[24];
    if (smk_rd.on) {
        smk_rd_knob(kn, d);
        return;
    }
    smk_sheet_at(1, kn);
    if (cu.scr != SCR_HOME && smk_pop.list &&
        (cu.scr == SCR_SQ ? kn != 4u && kn != 6u : cu.scr == SCR_SQED || cu.scr == SCR_DRUM ? kn != 5u : kn != 3u && kn != 4u))
        smk_pop.until = 0;                       /* (the page and its colour come back) */
    if (cu.scr == SCR_SQ && squ.pat < SQ_NPAT && (kn == 4u || (kn == 6u && !sq_arps_open()))) {
        smk_row_sound(d);                        /* (K4 the sound, as on the main screen) */
        return;
    }
    if (cu.scr != SCR_HOME && kn >= 5u) {        /* (a page: its four knobs) */
        uint32_t l = kn != 5u ? 0u : cu.scr == SCR_DRUM ? SMK_L_RHY : cu.scr == SCR_SQED && squ.trk == SQ_DRUMS ? SMK_L_DRUM : 0u;
        if (l)
            smk_list_open(l);
        ui_knob_turn((int)kn - 5, d);
        if (l)
            smk_sound_show(l);
        return;
    }
    if ((kn == 2u && (cu.scr == SCR_GLO || cu.scr == SCR_FX || cu.scr == SCR_EDIT)) || (kn == 4u && cu.scr == SCR_GLO)) {
        /* (K2: the pages, the effects. K4 stays the sound, so that it can be changed there; GLOBE needs none) */
        ui_select(d > 0 ? 1 : -1);
        return;
    }
    if (cu.scr == SCR_SAVE)
        return;
    if (sq_screen(cu.scr)) {                     /* SCR_SQ: K3 pattern, K2 row, K4 its sound; SCR_SQED: K2 step, K3 line/drum, K4 row */
        if (dm_holding()) {
            dm_hold_turn(d);
        } else if (cu.scr == SCR_SQ) {
            if (kn == 3u)
                ui_select(d);
            else
                ui_algo(d);
        } else if (kn == 4u) {
            int t = clampi(squ.trk + d, 0, SQ_NTRK - 1);
            if (t != squ.trk) {
                squ.trk = (uint8_t)t;
                squ.sel_down = 0;
                squ.nofr = (uint8_t)(t == SQ_DRUMS);
                sq_open();
                cf_send_config();                /* (the keys: this track's sound) */
            }
        } else if (kn == 2u) {
            if (squ.trk != SQ_DRUMS) {
                sq_carry_turn(d);
                smk_para.used |= squ.edit_down != 0;
            } else if (squ.nofr) {
                squ.nofr = 0;
                sq_clamp();
            } else {
                sq_pat_t *p = sq_cur();
                while (d) {
                    int s = squ.step + (d > 0 ? 1 : -1);
                    if (s >= (int)SQ_ST(p)) {
                        squ.bar = (uint8_t)sq_own_bar(p, squ.bar, 1);
                        s = 0;
                    } else if (s < 0) {
                        squ.bar = (uint8_t)sq_own_bar(p, squ.bar, -1);
                        s = (int)SQ_ST(p) - 1;
                    }
                    squ.step = (uint8_t)s;
                    d += d > 0 ? -1 : 1;
                }
            }
        } else if (squ.trk == SQ_DRUMS) {        /* K3 on Drums: the drum */
            int i = clampi((int)smk_lane_pad(squ.lane) + d, 0, 7);
            if (SMK_PAD_LANE[i] != squ.lane) {
                squ.lane = SMK_PAD_LANE[i];
                if (!cf_sn.sq_on)
                    sq_hear(sq_cur(), squ.lane);
            }
        } else if (squ.oct_down) {               /* K3 on Chords, Bass, Layer */
            sq_carry_turn(d);
        } else if (squ.nofr) {
            squ.nofr = 0;
        } else {
            sq_pat_t *p = sq_cur();
            for (; d; d += d > 0 ? -1 : 1) {
                int s = d > 0 ? 1 : -1, i = squ.edit_down && !squ.mv ? sq_at(p, squ.trk, squ.bar, squ.step) : -1;
                int b = i >= 0 ? p->ev[i].bar : squ.bar, st0 = (int)sq_steps(p, squ.trk, (uint32_t)b);
                int stp = i >= 0 ? (int)(p->ev[i].pos / (SQ_U / (uint32_t)st0)) : squ.step;
                int nb = (int)sq_own_bar(p, b, s), st1 = (int)sq_steps(p, squ.trk, (uint32_t)nb);
                int ns = stp * st1 / st0;
                sq_carry_turn(s > 0 ? st0 - stp + ns : -(stp + st1 - ns));
                smk_para.used |= squ.edit_down != 0;
            }
        }
        return;
    }
    if (cu.scr == SCR_DRUM && kn == 3u) {        /* (the rhythms: as the patterns) */
        ui_select(d);
        return;
    }
    if (cu.scr != SCR_HOME || !smk_kbank)
        switch (kn) {
        case 2:
            cs.chord.scale = (uint8_t)clampi(cs.chord.scale + d, 0, CF_NSCALES - 1);
            cu_spell_update();
            cf_send_config();
            smk_scale_name(b, sizeof b);
            smk_show(cs.chord.quantize == CF_Q_OFF ? "Scale (off)" : "Scale", b, -1);
            return;
        case 3:
        case 4:
            if (cu.scr == SCR_EDIT)
                smk_edit_sound(kn == 3u ? CF_PART_BASS : CF_PART_CHORD, d);
            else
                smk_sound_turn(kn == 3u || (cu.scr == SCR_HOME && smk_bass) ? CF_PART_BASS : CF_PART_CHORD, d);
            return;
        case 5:
            cf_voicing_steps = (int8_t)clampi(cf_voicing_steps + d, -12, 12);
            cf_send_config();
            smk_show_n("Voicing", cf_voicing_steps, 0, (cf_voicing_steps + 12) * 255 / 24);
            return;
        case 6: smk_glide_turn(d); return;
        case 7:
            cs.chord.tonic = (uint8_t)wrapi(cs.chord.tonic + d, 12);
            cu_spell_update();
            cf_send_config();
            smk_scale_name(b, sizeof b);
            smk_show(cs.chord.quantize == CF_Q_OFF ? "Key (SCALE is off)" : "Key", b, -1);
            return;
        case 8:
            if (cf_sn.ext_clock)
                return;
            cs.bpm = (uint16_t)clampi(cs.bpm + d, 30, 300);
            smk_tempo_set = 1;
            cf_send_metro();
            cf_send_config();
            smk_show_n("Tempo", cs.bpm, " BPM", -1);
            return;
        default: return;
        }
    switch (kn) {
    case 2:
        cs.arp.mode = (uint8_t)wrapi(cs.arp.mode + d, CF_ARP_NMODES);
        cf_send_config();
        smk_show(cu.arp_on ? "Arpeggio" : "Arpeggio (off)", CF_ARP_NAME[cs.arp.mode], -1);
        break;
    case 3:
        cs.arp.rate = (uint8_t)clampi(cs.arp.rate + d, 0, (int)CF_ARP_NRATES - 1);
        cf_send_config();
        smk_show("Arpeggio speed", CF_ARP_RATE[cs.arp.rate], -1);
        break;
    case 4:
        cs.arp.oct = (uint8_t)clampi(cs.arp.oct + d, 1, 4);
        cf_send_config();
        smk_show_n("Arpeggio range", cs.arp.oct, cs.arp.oct > 1u ? " octaves" : " octave", -1);
        break;
    case 5:
        cs.arp.gate = (uint8_t)clampi(cs.arp.gate + d * 5, 20, 100);
        cf_send_config();
        smk_show_n("Note length", cs.arp.gate, "%", (cs.arp.gate - 20) * 255 / 80);
        break;
    case 6: smk_env_turn(0, "Attack", d); break;
    case 7: smk_env_turn(3, "Release", d); break;
    case 8:
        smk_list_open(SMK_L_RHY);
        dm_knob_turn(0, d);
        smk_sound_show(SMK_L_RHY);
        break;
    default: break;
    }
}

/* every frame's input: the buttons by their place, the knobs by theirs (no calibration of them on this unit) */
static void smk_input(uint32_t pressed)
{
    uint32_t i;
    int32_t d;
    if (smk_long.btn == SMK_BTN_PATCH + 1u && !((fm1_in.buttons >> SMK_BTN_PATCH) & 1u)) {
        if (!smk_long.fired) {
            smk_start();
            smk_show("Start", cf_snd[0].name, -1);
        }
        smk_long.btn = 0;
    }
    for (i = 0; i < FM1_NBTN; i++)
        if ((pressed >> i) & 1u) {
            smk_button(i);
            cu.idle_ms = 0;
        }
    smk_poll();
    for (i = 1; i < FM1_NENC; i++)
        if ((d = smk_enc_take(i)) != 0) {
            smk_knob(i + 1u, d);
            cu.idle_ms = 0;
        }
    if (cu.scr == SCR_HOME && !smk_kbank && !smk_rd.on && !tour.step)
        for (i = 2; i < 4u; i++) {               /* K3, K4 on the way to the next click: the list is there already */
            int32_t c = fm1_in.enc_cnt[i];
            if ((c > 1 || c < -1) && smk_enc_rest[i] < 50u) {
                uint32_t part = i == 2u || smk_bass ? CF_PART_BASS : CF_PART_CHORD;
                smk_list_open(part);
                smk_sound_show(part);
            }
        }
}

/* -------------------------------------------- wheels, pedal and faders --- */
/* the modulation wheel's job (GLOBE > Expression): brighter (cf_fx.c cf_bright), or a vibrato of the chords' part, or the
 * FM-1's pressure effects, its tremolo (in time) or its phaser */
/* a chord pad that stays down, pressed harder than it lay there after a quarter of a second (ref): as the modulation
 * wheel, whatever that does. So a hard hit changes nothing, and neither does a heavy hand */
static struct { uint8_t now, ref[8]; int32_t v; } smk_sq;
static int smk_squeeze(void)                     /* 1: changed */
{
    uint32_t q, pr, to = 0;
    uint8_t was = smk_sq.now;
    for (q = 0; q < 8u; q++) {
        pr = fm1_in.pad_press[(q & 3u) + (q >> 2) * 8u];
        if (!((smk_cdown >> q) & 1u) || cu.now - smk_ctap_t < 250u)
            smk_sq.ref[q] = 127;
        else if (pr < smk_sq.ref[q])
            smk_sq.ref[q] = (uint8_t)pr;
        if (SMK_PRESS() && !smk_rd.on && !SMK_REMOTE() && pr > smk_sq.ref[q] + 12u && (pr - smk_sq.ref[q] - 12u) * 2u > to)
            to = (pr - smk_sq.ref[q] - 12u) * 2u;
    }
    to = to > 127u ? 127u : to;
    smk_sq.v += ((int32_t)(to << 8) - smk_sq.v) / 4;
    if (!to && smk_sq.v < 512)
        smk_sq.v = 0;
    smk_sq.now = (uint8_t)(smk_sq.v >> 8);
    return smk_sq.now != was;
}
static uint8_t smk_mod_job(void) { return smk_rd.on ? smk_rd_job() : smk_mod_to; }   /* (the round has its own) */
static void smk_mod_apply(void)
{
    uint8_t m = smk_wh.mod > smk_sq.now ? smk_wh.mod : smk_sq.now, job = smk_mod_job(), e = job == SMK_MOD_DIST ? CFX_DIST : job == SMK_MOD_ECHO ? CFX_DELAY :
                              job == SMK_MOD_REV ? CFX_REVERB : job == SMK_MOD_PHASE && smk_rd.on ? CFX_PHASER : 0xFF;
    cf_bright = job == SMK_MOD_BRIGHT ? m : 0;
    cf_vib_depth = job == SMK_MOD_VIB ? m : 0;
    cf_channel_pressure = 0;
    cf_at_dest = job == SMK_MOD_PHASE ? 2 : 1;
    cf_channel_pressure = job == SMK_MOD_TREM || (job == SMK_MOD_PHASE && !smk_rd.on) ? m : 0;
    if (e != smk_fx_e || (e != 0xFFu && m != smk_fx_up)) {   /* (an effect of the chain, raised) */
        smk_fx_e = e;
        smk_fx_up = m;
        cf_fx_apply(smk_rd.on ? &smk_rd.fx : &cs.fx);
    }
}
/* the wheels: the pitch wheel bends the three parts (and goes out as pitch bend), the modulation wheel does its job
 * (smk_mod_apply); brightness goes out as CC 74, from its middle up: never as CC 1 on the chords' channel, which most
 * sounds answer with a vibrato. Called more often than the scan runs: one step a scan frame */
static void cr_smk_wheels(void)
{
    static uint32_t seen;
    int16_t was = smk_wh.bend;
    uint8_t mod = smk_wh.mod;
    uint32_t fr = fm1_in.frames, u;
    if (fr < 300u || fr == seen)                 /* (the first readings settle) */
        return;
    seen = fr;
    smk_wheels_step(&smk_wh, fm1_in.wheel[0], fm1_in.wheel[1]);
    if (smk_wh.bend != was) {
        u = (uint32_t)((int32_t)smk_wh.bend + 8192);
        fm1_irq_off();
        midi_event(0xE0u, 0, u & 0x7Fu, (u >> 7) & 0x7Fu);
        midi_event(0xE0u, 1, u & 0x7Fu, (u >> 7) & 0x7Fu);
        midi_bend_target[2] = midi_bend_target[0];
        trk[2].bend_raw = smk_wh.bend;
        fm1_irq_on();
        cu.idle_ms = 0;
    }
    if (smk_wh.mod != mod) {
        smk_mod_apply();
        smk_mod_new = 1;
        cu.idle_ms = 0;
    }
    if (smk_squeeze())
        smk_mod_apply();
    if (!SMK_REMOTE() || cf_remote_twin)
        pnl_levels(0);                           /* (and out over USB) */
}

/* the pedal: a switch of either kind. Its rest is learnt once the readings settle after power-on (an empty jack
 * rests too); down is far from it. It keeps the notes sounding (cf_play.c cfp_sus); with the arpeggio on it keeps the
 * chord instead, so the arpeggio plays on (cf_chord.c's HOLD). After ChoralRoot's cr_ui.c cr_smk_pedal */
static void smk_pedal(void)
{
    enum { DOWN = 400, UP = 250, DEB = 8 };
    static uint32_t seen, t_flip;
    static int32_t acc, rest;
    static uint8_t ready, on;
    uint32_t fr = fm1_in.frames;
    int32_t r, d;
    if (fr < 300u || fr == seen)
        return;
    seen = fr;
    if (!ready)
        acc = (int32_t)fm1_in.pedal * 16;
    acc += ((int32_t)fm1_in.pedal * 16 - acc) / 4;
    r = acc / 16;
    if (!ready) {
        ready = 1;
        rest = r;
        t_flip = fr;
        return;
    }
    d = r > rest ? r - rest : rest - r;
    if ((on ? d > UP : d > DOWN) == on)
        t_flip = fr;
    else if (fr - t_flip >= DEB) {
        on ^= 1u;
        smk_pedal_on = on;
        cu.idle_ms = 0;
    }
}
static void smk_pedal_poll(void)                 /* every frame */
{
    static uint32_t sent;
    int on, hold;
    if (!smk_piano() && !smk_rd.on)
        smk_sus = 0;
    on = smk_pedal_on || (smk_sus && !smk_rd.on);
    hold = on && !smk_bass && (cu.arp_on || smk_repeat);
    cfp_sus = (uint8_t)(on && !hold);
    if ((cf_sn.out.hold != 0) != hold && cu.now - sent > 60u) {   /* (HOLD's key is a tap: once, then its answer) */
        sent = cu.now;
        cf_post(CFE_KEY, SMK_HOLD_KEY, 0, 1);
        cf_post(CFE_KEY, SMK_HOLD_KEY, 0, 0);
    }
}

/* the volumes on the faders: what the hands play; in the sequencer the rows, as K1 there. The drums are one kit */
static const char *smk_vol(uint32_t i, uint32_t *v)
{
    static const char *const NM[2][3] = {{"Chords volume", "Bass volume", "Drums volume"}, {"Chords row", "Bass row", "Drums row"}};
    uint32_t q = cu_in_seq();
    *v = i == 2u ? cs.level_drums : !q ? cs_live(&cs, i) : i ? cs.bass_level : cs.level_chord;
    return NM[q][i];
}
static uint32_t smk_row_fx(uint32_t e) { return e == CFX_FILTER ? SQX_LP : e == CFX_DIST ? SQX_DIST : e == CFX_REVERB ? SQX_REV : SQX_N; }
/* every frame: the parts take the effects of the current pattern's rows (none: the main screen, the round), and GLOBE's
 * page is kept */
static void smk_rows_poll(void)
{
    static const uint8_t NONE[SQX_N];
    uint32_t cur = smk_rd.on ? 0xFFu : sq_cur_pat(), t, top = 0;
    for (t = 0; t < SQ_NTRK; t++) {
        const uint8_t *v = cur < SQ_NPAT ? sq_fx[cur][t] : NONE;
        row_lp_v[t] = v[SQX_LP];
        trk[t].p[P_DIST] = (int16_t)(v[SQX_DIST] * 4);
        trk[t].p[P_REV] = (int16_t)(v[SQX_REV] * 4);
        top = v[SQX_REV] > top ? v[SQX_REV] : top;
    }
    row_rev = (int32_t)(top * 4u * 258u);
    if (cu.scr == SCR_GLO)
        smk_glo_pg = cu.page[SCR_GLO] & 7u;
}
/* the faders. A value holds until its fader moves; the fader moved takes it over at once (a fader that did nothing
 * until it met the value would look broken) */
static void smk_fader(uint32_t i, int v)
{
    uint32_t e, q;
    if (smk_rd.on) {
        smk_rd_fader(i, v);
        return;
    }
    e = smk_fx_of(i);
    if (e == 0xFFu) {
        smk_show("This fader is free", smk_fbank == 2u ? "Faders 1 to 3" : "FX adds effects", -1);
        return;
    }
    if (e >= 0xF0u) {
        if (e == 0xF2u || cu_in_seq())
            *(e == 0xF0u ? &cs.level_chord : e == 0xF1u ? &cs.bass_level : &cs.level_drums) = (uint8_t)v;
        else
            cs_live_set(&cs, e & 1u, (uint32_t)v);
        cf_send_config();
    } else if (cu_in_seq() && squ.pat < SQ_NPAT && smk_row_fx(e) < SQX_N) {   /* (on a pattern's pages: the row's own) */
        char nm[20];
        sq_fx[squ.pat][squ.trk][smk_row_fx(e)] = (uint8_t)((v * 31 + 63) / 127);
        str_cpy(nm, SQ_TRK_NAME[squ.trk & 3], sizeof nm);
        str_cpy(nm + str_len(nm), " ", 2);
        str_cpy(nm + str_len(nm), CFX_NAME[e], 12);
        smk_show_n(nm, v * 100 / 127, "%", v * 255 / 127);
        return;
    } else {                                     /* (at nothing it stays on, so it keeps its fader: cf_fx_apply) */
        if (e == CFX_FILTER)
            cs.fx.v[e][1] = smk_lpf_at(cs.fx.v[e][0], v);
        else
            cs.fx.v[e][e == CFX_DIST ? 0 : 2] = (uint8_t)(v * 100 / 127);
        if (!cs.fx.on)                           /* (all off by hand: the fader moved brings them back) */
            cs.fx.on = smk_fx_mask;
        cf_fx_apply(&cs.fx);
    }
    smk_show_n(e >= 0xF0u ? smk_vol(e - 0xF0u, &q) : CFX_NAME[e], v * 100 / 127, "%", v * 255 / 127);
}
static int16_t smk_fad_at[4] = {-1, -1, -1, -1};   /* where each fader stands; it does something when it leaves there */
static void smk_faders(void)
{
    int16_t *const at = smk_fad_at;
    static uint8_t live[4];
    static uint16_t bank;                        /* (what the faders are: another set, and none is moving) */
    static uint32_t t[4];
    uint32_t i;
    if (bank != (smk_fbank << 8 | cs.fx.on | smk_fx_mask)) {
        bank = (uint16_t)(smk_fbank << 8 | cs.fx.on | smk_fx_mask);
        for (i = 0; i < 4u; i++)
            live[i] = 0;
    }
    for (i = 0; i < 4u; i++) {
        int v = fm1_in.fader[i], d = v - at[i];
        if (at[i] < 0 || (SMK_REMOTE() && !cf_remote_twin)) {         /* (a host's, cf_smkr.c: where it stands moves nothing later) */
            at[i] = (int16_t)v;
            live[i] = 0;
            continue;
        }
        if (live[i] && cu.now - t[i] > 1500u)
            live[i] = 0;                         /* (at rest: a reading that creeps moves nothing) */
        if (d == 0 || (!live[i] && d < 4 && d > -4))
            continue;
        at[i] = (int16_t)v;
        live[i] = 1;
        t[i] = cu.now;
        pnl_fader(i, (uint32_t)v);
        if (SMK_REMOTE())
            continue;
        smk_sheet_at(2, i + 1u);
        if (!smk_ck.on && !pnl_ctl)
            smk_fader(i, v);
        cu.idle_ms = 0;
    }
}

static void cr_smk_frame(void)                   /* main.c, once a frame */
{
    static uint8_t vol;
    int k1;
    cr_smk_wheels();
    smk_pedal();
    smk_lv_row = cu_in_seq() || cf_sn.sq_rec != 0xFFu;   /* (a row open, a take: what is heard is what it will be) */
    if (fm1_in.frames < 300u || !cu.booted)
        return;
    if (!pnl_ctl && !SMK_REMOTE())
        smk_pedal_poll();
    smk_faders();
    if (SMK_REMOTE()) {                          /* (the panel is a host's: cf_smkr.c) */
        fm1_irq_off();
        k1 = smk_master_d;
        smk_master_d = 0;
        if (!cf_remote_twin)
            tx_poll(fm1_ms);
        fm1_irq_on();
        vol = smk_master_seq;
        if (cf_remote_twin) {
            if (k1)
                pnl_knob(SMK_ENC_MASTER, k1);
            pnl_frame();
        }
        return;
    }
    if (smk_mod_new) {
        smk_mod_new = 0;
        if (!pnl_ctl && !smk_ck.on)
            smk_show_n(SMK_MOD_NAME[smk_mod_job()], smk_wh.mod * 100 / 127, "%", smk_wh.mod * 255 / 127);
    }
    fm1_irq_off();
    k1 = smk_master_d;
    smk_master_d = 0;
    fm1_irq_on();
    if (k1) {
        pnl_knob(SMK_ENC_MASTER, k1);
        if (smk_ck.on)
            smk_ck.enc[SMK_ENC_MASTER] = (int16_t)(smk_ck.enc[SMK_ENC_MASTER] + k1);
    }
    pnl_frame();
    if (vol != smk_master_seq) {                 /* K1, the volume (hal/smk_input.h): what it is now */
        vol = smk_master_seq;
        smk_sheet_at(1, 1);
        cs.arp_keep = (uint8_t)(0x80 | ((smk_master * 127 + 511) / 1023));   /* (kept: cf_settings.c smk_vol_load) */
        if (!smk_ck.on)
            smk_show_n("Volume", (int)(smk_master * 100 / 1023), "%", (int)(smk_master * 255 / 1023));
        cu.idle_ms = 0;
    }
}

/* -------------------------------------------------------------- lights --- */
static void smk_leds(void)
{
    const uint8_t (*const DC)[3] = smk_pal->drum_led;
    uint32_t i, now = cf_sn.now_ms;
    for (i = 0; i < SMK_NLED; i++)
        fm1_led[i] = 0;
    fm1_led[SMK_BTN_KNOB_BANK] = smk_kbank;
    fm1_led[SMK_BTN_FADER_BANK] = smk_fbank != 0;
    fm1_led[SMK_BTN_OCT_DN] = cs.chord.octave < 0 || smk_bass;
    fm1_led[SMK_BTN_OCT_UP] = cs.chord.octave > 0;
    fm1_led[SMK_BTN_ARP] = smk_rd.on ? rnd.arp : sq_keys_arp();
    fm1_led[SMK_BTN_REPEAT] = smk_rd.on ? rnd.dsix : smk_sq_steps() ? squ.d16 : sq_swap || (smk_repeat && !sq_screen(cu.scr));
    fm1_led[SMK_BTN_SCALE] = cs.chord.quantize != CF_Q_OFF;
    fm1_led[SMK_BTN_CHORD] = cs.chord.algo == CF_ALG_TOP_LOCK && !smk_pna.on;
    fm1_led[SMK_BTN_GLOBE] = cu.scr == SCR_GLO || (smk_rd.on && smk_rd.menu);
    fm1_led[SMK_BTN_PARA] = cu.scr == SCR_EDIT || cu.scr == SCR_SAVE || cu.scr == SCR_SQED;
    fm1_led[SMK_BTN_FX] = cs.fx.on != 0;
    fm1_led[SMK_BTN_SEQ] = cu.scr == SCR_DRUM || sq_screen(cu.scr);
    fm1_led[SMK_BTN_PLAY] = cf_sn.dm_on || cf_sn.sq_on || (smk_rd.on && rnd.run);
    fm1_led[SMK_BTN_REC] = sqk.on || cf_sn.sq_rec != 0xFFu ? (uint8_t)((cu.now / 250u) & 1u) : smk_rd.on;
    tour_leds();
    if (padled_hold_until && (int32_t)(fm1_ms - padled_hold_until) < 0)
        return;
    if (smk_rd.on) {
        smk_rd_leds();
        return;
    }
    if (cf_intro_on) {                           /* the start: each pad comes on, as on the screen (cf_splash.c) */
        for (i = 0; i < SMK_NPAD; i++) {
            uint32_t q = smk_pad_role(i), c = q < 8u ? q & 3u : (q & 3u) + 4u, r = q >> 2 & 1u;
            const uint8_t *k = q < 8u ? smk_pal->kind_led[SMK_PAD_FIELD[q] - 1u] : DC[q - 8u];
            uint32_t m = cf_intro_t >= 60u + (c + r) * 70u ? 9u : 0u;
            padled_set(i, (uint8_t)(k[0] * m / 9u), (uint8_t)(k[1] * m / 9u), (uint8_t)(k[2] * m / 9u));
        }
        return;
    }
    if (smk_sq_steps()) {                        /* the steps of the drum picked, in its colour; the one playing white */
        sq_pat_t *pt = sq_cur();
        const uint8_t *c = DC[smk_lane_pad(squ.lane)];
        uint32_t st = (uint32_t)SQ_ST(pt), at = 0xFFu, h = pt->hit[squ.lane][squ.bar], base = squ.step & ~7u;
        if (cf_sn.sq_on && cf_sn.sq_pat == squ.pat && cf_sn.sq_bt && sq_trk_bar(pt, SQ_DRUMS, cf_sn.sq_n) == squ.bar)
            at = cf_sn.sq_t * st / cf_sn.sq_bt;
        for (i = 0; i < SMK_NPAD; i++) {
            uint32_t q = smk_pad_role(i);
            if (!squ.d16 && q >= 8u) {
                uint32_t d = q - 8u, lt = cf_sn.sq_lane_t[SMK_PAD_LANE[d]];
                smk_led(i, DC[d], d == smk_lane_pad(squ.lane) ? 14u : lt && now - lt < 110u ? 8u : 2u);
            } else {
                uint32_t s = squ.d16 ? i : base + q, v = sq_hit_vel(h, s);
                uint32_t m = s >= st ? 0u : sq_hit(h, s) ? (v == SQV_SOFT ? 5u : v == SQV_LOUD ? 18u : 14u) : s % 4u ? 0u : 1u;
                if (s == at)
                    padled_set(i, 70, 70, 70);
                else
                    smk_led(i, c, m);
            }
        }
        return;
    }
    if (smk_sq_pats()) {                         /* the patterns: the one shown bright, those with music lit, the one that
                                                  * comes in next blinking; the drum pads as ever */
        for (i = 0; i < 8u; i++) {
            uint32_t m = sq_has(i) ? 5u : 1u;
            if (cf_sn.sq_on && cf_sn.sq_next == i)
                m = (cu.now / 125u) & 1u ? 14u : 2u;
            else if (i == squ.pat || (squ.pat == SQ_SONGPG && cf_sn.sq_on && cf_sn.sq_pat == i))
                m = 14u;
            smk_led((i & 3u) + (i >> 2) * 8u, DC[i], m);
        }
    }
    if (smk_pna.on) {                            /* the notes, each in its degree's colour, bright as it sounds */
        for (i = 0; i < SMK_NPAD; i++) {
            uint32_t k, on = 0, h = smk_pn_hue(i);
            for (k = 0; cf_sn.out.sounding && k < cf_sn.out.n; k++)
                on |= cf_sn.out.note[k] == smk_pn_note(i);
            smk_led(i, smk_rd_col(h, 1), on ? 17u : h ? 2u : 5u);
        }
        return;
    }
    for (i = 0; i < SMK_NPAD; i++) {
        uint32_t q = smk_pad_role(i), m;
        if (q < 8u && smk_sq_pats())
            continue;
        if (q < 8u) {                            /* a chord type: the colour of its chord, bright while in the chord */
            int on = cu.scr == SCR_EDIT ? q == cu.edit_sec : (cf_sn.out.buttons >> q) & 1u;
            const uint8_t *c = smk_pal->kind_led[SMK_PAD_FIELD[q] - 1u];
            uint8_t o[3];
            if (cu.scr == SCR_EDIT) {            /* the editor: its sections, tinted by their job (smk_accent_now) */
                uint32_t j = cfe_sec_job(cu.edit_part, q);
                c = DC[smk_edit_dc()];
                if (j != JOB_NONE) {
                    smk_turn(o, c, DC[SMK_JOB_DC[j]]);
                    c = o;
                }
            }
            smk_led(i, c, tour_pad(q) ? (tour_blink() ? 16u : 0u) : on ? 14u : cu.scr == SCR_EDIT ? 3u : 2u);
        } else if (q == 15u && smk_piano()) {    /* sustain: white, bright while it is on */
            m = smk_sus ? 70u : 6u;
            padled_set(i, (uint8_t)m, (uint8_t)m, (uint8_t)m);
        } else {                                 /* a drum: its own colour, bright as it sounds */
            const uint8_t *c = cu.scr != SCR_EDIT || q > 9u ? DC[q - 8u] : q == 8u ? smk_pal->kind_led[0] : DC[4];   /* (the
                                                  * editor: the chords' and the bass's colour, as their rows) */
            uint32_t at = cf_sn.sq_lane_t[SMK_PAD_LANE[q - 8u]];
            int on = cu.scr == SCR_EDIT && q < 10u ? cu.edit_part == (q == 8u ? CF_PART_CHORD : CF_PART_BASS) :
                     at && now - at < 110u;
            smk_led(i, c, tour_pad(q) ? (tour_blink() ? 16u : 0u) : on ? 14u : cu.scr == SCR_EDIT && q > 9u ? 0u : 2u);   /* (the
                                                  * editor lights only its own pads: a drum there as it sounds) */
        }
    }
}

/* ---- the hardware check: what every control reads, on one screen. Keys and pads play as ever; the buttons, the knobs
 * and the faders only show. PATCH leaves */
static int smk_check_input(uint32_t pressed)     /* 1: the check is open and took the input */
{
    uint32_t i, k;
    uint64_t now = fm1_in.keys, fresh;
    if (!smk_ck.on)
        return 0;
    if ((pressed >> SMK_BTN_PATCH) & 1u) {
        smk_start();
        smk_show("Start", cf_snd[0].name, -1);
        return 1;
    }
    for (i = 0; i < FM1_NBTN; i++)
        if ((pressed >> i) & 1u)
            smk_ck.btn = (uint8_t)(i + 1u);
    for (i = 0; i < FM1_NENC; i++)
        if (i != SMK_ENC_MASTER)
            smk_ck.enc[i] = (int16_t)(smk_ck.enc[i] + smk_enc_take(i));
    fresh = now & ~smk_ck.keys;
    smk_ck.keys = now;
    for (k = 0; k < FM1_NKEY; k++)
        if ((fresh >> k) & 1u) {
            smk_ck.key = (uint8_t)(k + 1u);
            smk_ck.vel = fm1_in.key_vel[k];
        }
    for (i = 0; i < SMK_NPAD; i++)
        if (fm1_in.pad_st[i] >= 0x80u && fm1_in.pad_press[i] && (smk_ck.pad != i + 1u || fm1_in.pad_press[i] > smk_ck.pvel)) {
            smk_ck.pad = (uint8_t)(i + 1u);
            smk_ck.pvel = fm1_in.pad_press[i];
        }
    if (pressed)
        cu.idle_ms = 0;
    return 1;
}
static void smk_ck_num(int x, int y, int v, uint8_t c)
{
    char b[12];
    kint(b, v, 0);
    fb_text_c(&CF_FONT_UI, x, y, b, c, 1);
}
static void smk_check_draw(void)
{
    static const char *const LBL[4] = {"F1", "F2", "F3", "F4"};
    char b[32];
    uint32_t i;
    fb_fill(FL_BG);
    fb_text(&CF_FONT_UI, 4, 2, "Hardware check", FL_INK, 1);
    fb_text_r(&CF_FONT_UI, 236, 2, "[PATCH] leaves", FL_INK3, 1);
    fb_text(&CF_FONT_UI, 4, 20, "Key", FL_INK3, 1);
    fb_text(&CF_FONT_UI, 128, 20, "Touch", FL_INK3, 1);
    if (smk_ck.key) {
        cf_pc_name((smk_ck.key - 1) % 12, &cu_spell, b);
        fb_text(&CF_FONT_UI, 50, 20, b, C_ACC(0), 1);
        smk_ck_num(92, 20, smk_ck.key, FL_INK2);
        smk_ck_num(186, 20, smk_ck.vel, C_ACC(0));
    }
    fb_text(&CF_FONT_UI, 4, 36, "Button", FL_INK3, 1);
    if (smk_ck.btn)
        fb_text(&CF_FONT_UI, 50, 36, SMK_BTN_NAME[smk_ck.btn - 1u], C_ACC(0), 1);
    for (i = 0; i < SMK_NPAD; i++) {             /* the pads as they lie, filled by pressure */
        int x = 4 + (int)(i % 8u) * 29, y = i < 8u ? 56 : 80, h = fm1_in.pad_press[i] * 20 / 127;
        fb_rframe(x, y, 27, 22, fm1_in.pad_st[i] >= 0x80u ? C_ACC(0) : FL_INK3);
        if (h)
            fb_rect(x + 1, y + 21 - h, 25, h, C_ACC(1));
    }
    fb_text(&CF_FONT_UI, 4, 104, "Pad", FL_INK3, 1);
    if (smk_ck.pad) {
        smk_ck_num(56, 104, smk_ck.pad, C_ACC(0));
        smk_ck_num(186, 104, smk_ck.pvel, C_ACC(0));
    }
    fb_text(&CF_FONT_UI, 128, 104, "Press", FL_INK3, 1);
    for (i = 0; i < FM1_NENC; i++) {             /* the knobs' clicks */
        b[0] = 'K';
        b[1] = (char)('1' + i);
        b[2] = 0;
        fb_text_c(&CF_FONT_UI, 18 + (int)i * 29, 122, b, FL_INK3, 1);
        smk_ck_num(18 + (int)i * 29, 136, smk_ck.enc[i], smk_ck.enc[i] ? C_ACC(0) : FL_INK2);
    }
    for (i = 0; i < 4u; i++) {                   /* the faders */
        int x = 8 + (int)i * 28, h = fm1_in.fader[i] * 40 / 127;
        fb_rframe(x, 158, 14, 42, FL_INK3);
        if (h)
            fb_rect(x + 1, 199 - h, 12, h, C_ACC(1));
        fb_text_c(&CF_FONT_UI, x + 7, 202, LBL[i], FL_INK3, 1);
        smk_ck_num(x + 7, 216, fm1_in.fader[i], FL_INK2);
    }
    fb_text(&CF_FONT_UI, 124, 156, "Pitch", FL_INK3, 1);   /* the wheels: what they do, and their raw reading */
    smk_ck_num(184, 156, smk_wh.bend * 100 / 8191, C_ACC(0));
    smk_ck_num(220, 156, fm1_in.wheel[0], FL_INK3);
    fb_text(&CF_FONT_UI, 124, 172, "Mod", FL_INK3, 1);
    smk_ck_num(184, 172, smk_wh.mod * 100 / 127, C_ACC(0));
    smk_ck_num(220, 172, fm1_in.wheel[1], FL_INK3);
    fb_text(&CF_FONT_UI, 124, 188, "Pedal", FL_INK3, 1);
    smk_ck_num(220, 188, fm1_in.pedal, FL_INK3);
    fb_text(&CF_FONT_UI, 124, 204, "Battery", FL_INK3, 1);
    smk_ck_num(220, 204, fm1_in.batt, FL_INK3);
    cf_present();
}
/* the lights in the check: each held button's own; the pads red, green, blue, white from the left, bright when hit */
static void smk_check_leds(void)
{
    static const uint8_t RGB[4][3] = {{24, 0, 0}, {0, 24, 0}, {0, 0, 24}, {20, 20, 20}};
    uint32_t i;
    for (i = 0; i < SMK_NLED; i++)
        fm1_led[i] = i < FM1_NBTN ? (uint8_t)((fm1_in.buttons >> i) & 1u) : 0u;
    fm1_led[SMK_BTN_PATCH] = 1;
    for (i = 0; i < SMK_NPAD; i++) {
        uint32_t s = fm1_in.pad_st[i] >= 0x80u ? 8u : 1u, c = i % 4u;
        padled_set(i, (uint8_t)(RGB[c][0] * s), (uint8_t)(RGB[c][1] * s), (uint8_t)(RGB[c][2] * s));
    }
}
/* the lights of the controller: BT; each button while it is held, OCTAVE while the keys are shifted; the pads dim, by
 * their touch as they are hit */
static void smk_ctl_leds(void)
{
    uint32_t i, b = fm1_in.buttons;
    for (i = 0; i < SMK_NLED; i++)
        fm1_led[i] = i < FM1_NBTN ? (uint8_t)((b >> i) & 1u) : 0u;
    fm1_led[SMK_BTN_BT] = 1;
    fm1_led[SMK_BTN_OCT_DN] |= pnl.oct < 0;
    fm1_led[SMK_BTN_OCT_UP] |= pnl.oct > 0;
    for (i = 0; i < SMK_NPAD; i++) {
        uint32_t m = (pnl.pads >> i) & 1u ? 40u + pnl.press[i] : 6u;
        padled_set(i, 0, (uint8_t)(m / 2u), (uint8_t)m);
    }
}
