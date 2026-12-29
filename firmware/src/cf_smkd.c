/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* The round's panel: its pads, keys, knobs, faders, buttons and lights. The playing: cf_round.c; the screen:
 * cf_smkv.c smk_draw_round. SEQ REC on the main screen opens it, SEQ REC leaves it. Nothing in here changes a setting:
 * the sound, the effects, the octave and the speed are the round's own, and yours are back after it. SEQ takes the music
 * along into the SEQUENCER (smk_rd_keep). Included by cf_smk.c.
 *
 * The knobs and the wheel are in smk_rd_info's table; GLOBE shows them all with their values, and the round goes on. What
 * they are set to stays for the next round, until the power is off (the wheel's job for good).
 *
 * The left eight pads are the steps, the right upper four the drums. The right lower four are special, each its own
 * colour, on the pad and on the screen: MIX and FAST work while they are held, SOUND is the next sound, STAY (on when
 * it opens) lets the sounds stay. The faders count from the start as they stand; drums at the bottom would be silent, so
 * that one keeps them loud until it is moved. */
enum { RDP_MIX, RDP_FAST, RDP_SOUND, RDP_STAY };
static const char *const SMK_RD_NAME[4] = {"MIX", "FAST", "SOUND", "STAY"};
/* the round's colours are the table's too: its five notes red, orange, yellow, green, blue, its special pads pink, blue
 * green, violet, white (0..8, in this order) */
static const uint8_t *smk_rd_col(uint32_t i, int led)
{
    static const uint8_t AT[8] = {0, 14, 1, 5, 4, 2, 3, 6}, W[2][3] = {{250, 246, 236}, {42, 38, 38}};
    if (i > 7u)
        return W[led];
    return AT[i] > 9u ? (led ? smk_pal->kind_led : smk_pal->kind)[AT[i] - 10u] : (led ? smk_pal->drum_led : smk_pal->drum)[AT[i]];
}
static struct {
    uint8_t on, snd;                             /* it is open; its sound: 0 yours, 1.. SMK_RD_SND */
    int8_t oct;
    uint32_t snd_t;                              /* SOUND was pressed */
    cf_fx_t fx;
    uint8_t menu, seen, kit, amt[3];             /* GLOBE's sheet is open; it was open once: the drum kit and the amounts of
                                                  * distortion, phaser, reverb (0..100) are its own */
    uint8_t fd[4], hi;                           /* the faders as last set; the control moved last, 1.. (smk_rd_info) */
    uint32_t hi_t;
} smk_rd;
/* what the wheel does in the round, kept for good in the place of the interface's colour, which this unit has not (its
 * default, 3: distortion) */
static const uint8_t SMK_RD_JOB[SMK_MOD_N] = {SMK_MOD_DIST, SMK_MOD_PHASE, SMK_MOD_ECHO, SMK_MOD_REV, SMK_MOD_BRIGHT, SMK_MOD_VIB,
                                              SMK_MOD_TREM, SMK_MOD_OFF};
static uint32_t smk_rd_job_at(void) { return (cs.accent + 6u) % 9u % SMK_MOD_N; }
static uint8_t smk_rd_job(void) { return SMK_RD_JOB[smk_rd_job_at()]; }
static const struct { uint8_t eng; const char *name; } SMK_RD_SND[4] = {
    {ENGI_VA, "GLOW PLUCK"}, {ENGI_VA, "DREAM BELLS"}, {ENGI_PET, "CAT"}, {ENGI_PET, "DOG"}};

static void smk_rd_fx(void)                      /* the three amounts into its chain */
{
    static const uint8_t E[3] = {CFX_DIST, CFX_PHASER, CFX_REVERB};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        smk_rd.fx.v[E[i]][i ? 2 : 0] = i == 1u ? (uint8_t)(smk_rd.amt[1] * 7u / 10u) : smk_rd.amt[i];
        smk_rd.fx.on |= (uint8_t)(1u << E[i]);   /* (at nothing: off, cf_fx_apply) */
    }
    smk_rd.fx.v[CFX_DIST][2] = 70;               /* (its loudness: cf_fx.c cfx_even_out) */
    cf_fx_apply(&smk_rd.fx);
}
static void smk_rd_echo(void)                    /* the echo comes a step and a half later */
{
    uint32_t p = 20, ms = 45000u / rnd.bpm;
    while (p < 100u && xf_ms(p * 127u / 100u) < ms)
        p++;
    smk_rd.fx.v[CFX_DELAY][0] = (uint8_t)p;
    cf_fx_apply(&smk_rd.fx);
}
static void smk_rd_sound(int d)
{
    uint32_t own = cs.snd[0], at = own, k;
    if (cfk_edited(CF_PART_CHORD)) {             /* (your sound's edits, not yet a second old: kept now) */
        int s = -1;
        cfk_build(CF_PART_CHORD, &cfk_rec);
        if (!cr_safe && !cfs_restore_lock && (s = cfk_store_for(CF_PART_CHORD)) >= 0 && cfk_rec.check != cfk_st[s].saved)
            (void)cfk_write((uint32_t)s, &cfk_rec, ST_NOERASE);
    }
    do {
        smk_rd.snd = (uint8_t)wrapi(smk_rd.snd + d, 5);
        if (!smk_rd.snd)
            break;
        for (k = 0; k < ENGINES[SMK_RD_SND[smk_rd.snd - 1u].eng]->npresets; k++)
            if (cb_streq(ENGINES[SMK_RD_SND[smk_rd.snd - 1u].eng]->presets[k].name, SMK_RD_SND[smk_rd.snd - 1u].name))
                at = cf_snd_index(CF_PART_CHORD, SMK_RD_SND[smk_rd.snd - 1u].eng, pool_pos_factory(SMK_RD_SND[smk_rd.snd - 1u].eng, k));
    } while (at == own);
    smk_rd_snd = (uint16_t)(smk_rd.snd ? at + 1u : 0u);
    sq_snd_poll();
    smk_rd.snd_t = cu.now;
    smk_show("Sound", cf_snd[CF_PART_CHORD].name, -1);
}
static void smk_rd_fader_set(uint32_t i, int v);
static void smk_rd_in(void)
{
    uint32_t i;
    smk_guest_keep();
    smk_quiet();
    smk_rd.on = 1;
    smk_rd.snd = 0;
    smk_rd.oct = cs.chord.octave;
    smk_rd.fx = CFX_DEFAULT;                     /* (its own: with the main screen's reverb, whose fader is the drums'
                                                  * here, the drums were only half as loud) */
    smk_rd.fx.v[CFX_DELAY][1] = 45;
    smk_rd.fx.v[CFX_DELAY][2] = 24;
    if (!smk_rd.seen) {
        smk_rd.seen = 1;
        smk_rd.kit = (uint8_t)dm_kit(dm_cur());
        smk_rd.amt[2] = CFX_DEFAULT.v[CFX_REVERB][2];
    }
    smk_rd.menu = smk_rd.hi = 0;
    rnd.kit = smk_rd.kit;
    for (i = 0; i < 4u; i++)
        smk_rd_fader_set(i, i == 3u && fm1_in.fader[i] < 13u ? 127 : fm1_in.fader[i]);
    smk_rd_fx();
    smk_rd_echo();
    smk_mod_apply();
    cf_post(CFE_ROUND, 1, 0, (int32_t)(fm1_ticks() & 0x7FFFu));
}
static void smk_rd_out(void)                     /* (smk_quiet, smk_start: what plays ends there) */
{
    if (!smk_rd.on)
        return;
    smk_rd.on = 0;
    smk_rd_snd = 0;
    sq_snd_poll();
    smk_mod_apply();
    cf_send_config();
}
static void smk_rd_pad(uint32_t q, uint32_t vel) /* q: smk_pad_role; vel 0: let go */
{
    if (q == 12u + RDP_MIX) {
        rnd.mix = vel != 0;
    } else if (q == 12u + RDP_FAST) {
        rnd.fast = vel != 0;
    } else if (!vel) {
        return;
    } else if (q < 8u) {
        cf_post(CFE_ROUND, 4, q, (int32_t)vel);
    } else if (q < 12u) {
        cf_post(CFE_ROUND, 3, q - 8u, (int32_t)vel);
    } else if (q == 12u + RDP_SOUND) {
        smk_rd_sound(1);
    } else {
        rnd.stays = !rnd.stays;
        smk_show("Sounds", rnd.stays ? "stay" : "fade away", -1);
    }
}
static void smk_rd_key(uint32_t ek, uint32_t vel, uint32_t age)   /* (the panel's 37; age in ms, 250 at most) */
{
    age -= SMK_LATE / (FS / 1000u);              /* (cf_round.c rnd_event adds it) */
    cf_post(CFE_ROUND, 2, (uint8_t)clampi(48 + (int)ek + 12 * smk_rd.oct, 24, 108), (int32_t)(vel | (age > 250u ? 0u : age) << 7));
}
/* control i (0..7 the knobs, 8..11 the faders): its name, its value in words, its bar 0..255 (-1 none) */
static const char *smk_rd_info(uint32_t i, char v[14], int *bar)
{
    static const char *const NM[12] = {"Volume", "Wheel", "Kit", "Sound", "Distort", "Phaser", "Reverb", "Speed", "Filter", "Long", "Echo", "Drums"};
    uint32_t n = i == 0u ? smk_master * 100u / 1023u : i < 8u ? smk_rd.amt[(i - 4u) % 3u] : smk_rd.fd[i & 3u] * 100u / 127u;
    *bar = -1;
    if (i == 1u) {
        str_cpy(v, SMK_MOD_NAME[smk_rd_job()] + 5, 14);
    } else if (i == 2u) {
        str_cpy(v, SQ_KITS[rnd.kit % SQ_NKIT].name, 14);
    } else if (i == 3u) {
        str_cpy(v, cf_snd[CF_PART_CHORD].name, 14);
    } else if (i == 7u) {
        kint(v, rnd.bpm, 0);
        *bar = (rnd.bpm - 60) * 255 / 120;
    } else {
        kint(v, (int)n, "%");
        *bar = (int)(n * 255u / 100u);
    }
    return NM[i];
}
static void smk_rd_said(uint32_t i)              /* control i moved: said beside the ring, lit on GLOBE's sheet */
{
    char v[14];
    int bar;
    const char *nm = smk_rd_info(i, v, &bar);
    smk_rd.hi = (uint8_t)(i + 1u);
    smk_rd.hi_t = cu.now;
    smk_show(nm, v, bar);
}
static void smk_rd_knob(uint32_t kn, int d)      /* K2 .. K8 (K1 the volume, as ever) */
{
    if (kn == 2u) {
        cs.accent = (uint8_t)((clampi((int)smk_rd_job_at() + (d > 0 ? 1 : -1), 0, SMK_MOD_N - 1) + 3) % 9);
        smk_mod_apply();
        smk_rd_said(1);
    } else if (kn == 3u) {
        rnd.kit = smk_rd.kit = (uint8_t)wrapi(rnd.kit + (d > 0 ? 1 : -1), SQ_NKIT);
        smk_rd_said(2);
    } else if (kn == 4u) {
        smk_rd_sound(d > 0 ? 1 : -1);
        smk_rd_said(3);
    } else if (kn < 8u) {
        uint8_t *a = &smk_rd.amt[kn - 5u];
        *a = (uint8_t)clampi(*a + 5 * d, 0, 100);
        smk_rd_fx();
        smk_rd_said(kn - 1u);
    } else if (kn == 8u) {
        rnd.bpm = (uint16_t)clampi(rnd.bpm + 2 * d, 60, 180);
        smk_rd_echo();
        smk_rd_said(7);
    }
}
static void smk_rd_fader_set(uint32_t i, int v)
{
    cf_fx_t *f = &smk_rd.fx;
    smk_rd.fd[i & 3u] = (uint8_t)v;
    if (i == 0u) {
        f->v[CFX_FILTER][1] = smk_lpf_at(f->v[CFX_FILTER][0], v);
        f->on = (uint8_t)(v ? f->on | 1u << CFX_FILTER : f->on & ~(1u << CFX_FILTER));
    } else if (i == 1u) {
        rnd.ms = (uint16_t)(90 + v * v * 2200 / (127 * 127));
    } else if (i == 2u) {
        f->v[CFX_DELAY][2] = (uint8_t)(v * 80 / 127);
    } else {
        rnd.lev = (uint8_t)(v * 100 / 127);
    }
}
static void smk_rd_fader(uint32_t i, int v)
{
    smk_rd_fader_set(i, v);
    cf_fx_apply(&smk_rd.fx);
    smk_rd_said(8u + i);
}
/* SEQ: the music comes along, as a pattern of one bar in the first empty place, and goes on there: the notes into the
 * Chords with the round's sound, the hits into the Drums with its kit, at its tempo. Its effects stay behind. 0: there is
 * nothing in it, the SEQUENCER only opens */
static int smk_rd_keep(void)
{
    rnd_step_t t[RND_N];
    rnd_hit_t d[2u * RND_N][4];
    uint32_t i, j, k, n = 0, most = 1, u;
    int f = sq_home_free();
    sq_pat_t *p;
    char m[] = "Kept as  ";
    fm1_irq_off();
    memcpy(t, rnd.t, sizeof t);
    memcpy(d, rnd.d, sizeof d);
    fm1_irq_on();
    for (i = 0; i < RND_N; i++) {                /* (each as loud as it is by now: what has faded away is gone) */
        t[i].vel = (uint8_t)(t[i].vel * rnd_loud(t[i].wear) >> 7);
        t[i].n = t[i].vel ? t[i].n : 0u;
        n += t[i].n != 0u;
        most = t[i].n > most ? t[i].n : most;
    }
    for (i = 0; i < 2u * RND_N; i++)
        for (k = 0; k < 4u; k++)
            n += (d[i][k].vel = (uint8_t)(d[i][k].vel * rnd_loud(d[i][k].wear) >> 7)) != 0u;
    if (!n)
        return 0;
    if (f < 0) {
        smk_show("All patterns", "are full", -1);
        return 1;
    }
    squ.pat = (uint8_t)f;
    squ.trk = SQ_CHORDS;
    squ.bar = squ.step = 0;
    sqh.busy = 0;
    sq_undo_poll();                              /* (the undo: the place empty again) */
    if (!cf_sn.ext_clock)
        cs.bpm = rnd.bpm;
    smk_tempo_set = 1;
    cs.beats = 4;
    cf_send_metro();                             /* (first: the pattern's grid is this metre's) */
    p = &sq_st.pat[f];
    sq_fresh(p, 4);
    p->bars = 1;
    for (i = 0; i < SQ_NTRK; i++)
        p->tb[i] = 1;
    p->arp = 0;
    p->follow = 0;
    p->tonic = p->scale = 0;                     /* (C D E G A) */
    p->kit = rnd.kit;
    for (i = 0; i < SQ_NLANE; i++) {
        p->dkit[i] = rnd.kit;
        p->dlev[i] = rnd.lev;
    }
    for (i = 0; i < 2u * RND_N; i++)
        for (k = 0; k < 4u; k++)
            if (d[i][k].vel)
                sq_hit_put(&p->hit[RND_LANE[k]][0], i, d[i][k].vel);
    u = rnd.ms * rnd.bpm / 2500u;                /* (how long a note sounds, in 1/24 of a beat; to the next one at most) */
    for (i = 0; i < RND_N; i++) {
        sq_ev_t e = {0};
        if (!t[i].n)
            continue;
        for (j = 1; j < RND_N && !t[(i + j) % RND_N].n; j++)
            ;
        e.trk = SQ_CHORDS;
        e.pos = (uint8_t)(i * 12u);
        e.len = (uint16_t)clampi((int)u, rnd.arp ? 12 : 2, (int)j * 12);
        for (k = 0; k < t[i].n; k++) {           /* (low to high) */
            for (j = e.n++; j && e.note[j - 1u] > t[i].key[k]; j--)
                e.note[j] = e.note[j - 1u];
            e.note[j] = t[i].key[k];
        }
        e.root = (uint8_t)(e.note[0] % 12u);
        e.mask = 1;
        e.rootkey = 0xFF;
        e.algo_oct = (uint8_t)(CF_ALG_TOP | 3u << 2 | sq_lev(t[i].vel) << 5);
        sq_put(p, &e);
    }
    sq_arps[f][0] = sq_arps[f][1] = 0;
    memset(sq_fx[f], 0, sizeof sq_fx[0]);
    if (rnd.arp) {                               /* (as rnd_arp plays it: a note alone with its octave, two in turn, three
                                                  * up and back) */
        cf_arp_t a = cs.arp;
        a.mode = CF_ARP_EXC;
        a.rate = most > 2u ? 8u : 6u;
        a.oct = most > 1u ? 1u : 2u;
        a.gate = 85;
        p->arp = 1u << SQ_CHORDS;
        sq_arps[f][0] = (uint16_t)sq_arps_of(&a);
    }
    for (i = 0; i < 3u; i++) {
        memset(&cfps.r[f][i], 0, sizeof cfps.r[f][i]);
        cfk_drop((uint32_t)f + 1u, i);
    }
    if (smk_rd.snd)
        cfps_set((uint32_t)f, CF_PART_CHORD, &cf_snd[CF_PART_CHORD]);
    sq_touch();
    sqk.last = (uint8_t)f;
    sqk.song = 0;
    dm_chosen(0);
    ui_open(SCR_SQ);                             /* (first: the pattern shown has the round's sound, which stays loaded) */
    smk_rd_out();
    smk_pop.until = 0;
    smk_name_new = 1;
    cf_post(CFE_ROUND, 6, (uint32_t)f, 0);
    m[8] = (char)('A' + f);
    cf_message(m);
    return 1;
}
static int smk_rd_button(uint32_t id)            /* 1: taken */
{
    switch (id) {
    case SMK_BTN_REC:
        smk_quiet();
        smk_show("Round", "Off", -1);
        return 1;
    case SMK_BTN_PLAY:
        cf_post(CFE_ROUND, 5, 0, 0);
        smk_show("Round", "Fresh start", -1);
        return 1;
    case SMK_BTN_LEFT: smk_rd_sound(-1); return 1;
    case SMK_BTN_RIGHT: smk_rd_sound(1); return 1;
    case SMK_BTN_OCT_DN:
    case SMK_BTN_OCT_UP:
        smk_rd.oct = (int8_t)clampi(smk_rd.oct + (id == SMK_BTN_OCT_UP ? 1 : -1), -2, 2);
        smk_show_n("Octave", smk_rd.oct, 0, -1);
        return 1;
    case SMK_BTN_GLOBE:
    case SMK_BTN_FX:
    case SMK_BTN_KNOB_BANK:
    case SMK_BTN_FADER_BANK: smk_rd.menu ^= 1u; return 1;   /* (its menu: every control and its value) */
    case SMK_BTN_ARP:                            /* (each step's notes one after the other) */
        rnd.arp ^= 1u;
        smk_show("Arpeggio", rnd.arp ? "On" : "Off", -1);
        return 1;
    case SMK_BTN_REPEAT:                         /* (the drums on 8 or 16 steps) */
        rnd.dsix ^= 1u;
        smk_show("Drums", rnd.dsix ? "16 steps" : "8 steps", -1);
        return 1;
    case SMK_BTN_SEQ:
        if (smk_rd_keep())
            return 1;
        smk_quiet();                             /* (nothing in it: the SEQUENCER opens) */
        return 0;
    case SMK_BTN_PATCH:
    case SMK_BTN_BT: return 0;                   /* (they leave it by themselves) */
    default: smk_show("Not here", "SEQ REC: back", -1); return 1;
    }
}
/* the note of a step, 0..4 (C D E G A): its colour on the pad (the screen's: cf_smkv.c SMK_RD_PAL) */
static uint32_t smk_rd_hue(uint32_t note)
{
    uint32_t k = note % 12u;
    return k < 2u ? 0u : k < 4u ? 1u : k < 7u ? 2u : k < 9u ? 3u : 4u;
}
static void smk_rd_leds(void)
{
    uint32_t i, now = cf_sn.now_ms;
    for (i = 0; i < SMK_NPAD; i++) {
        uint32_t q = smk_pad_role(i), m, k;
        const uint8_t *c;
        static const uint8_t W[3] = {27, 27, 27};
        if (q < 8u) {                            /* a step: its note's colour, by how loud it still is; the one now bright */
            const rnd_step_t *s = &rnd.t[q];
            int at = rnd.run && rnd.i == q;
            c = s->n ? smk_rd_col(smk_rd_hue(s->key[0]), 1) : W;
            m = s->n ? (at ? 16u : 2u + rnd_loud(s->wear) * 5u / 128u) : at ? 8u : 1u;
        } else if (q < 12u) {                    /* the drums: each its colour, as on the main screen, bright as it sounds */
            k = cf_sn.sq_lane_t[SMK_PAD_LANE[q - 8u]];
            c = smk_pal->drum_led[q - 8u];
            m = k && now - k < 110u ? 16u : 2u;
        } else {                                 /* the special ones: never dark, full while they are on */
            c = smk_rd_col(5u + (q -= 12u), 1);
            m = (q == RDP_MIX ? rnd.mix : q == RDP_FAST ? rnd.fast : q == RDP_STAY ? rnd.stays : cu.now - smk_rd.snd_t < 200u) ? 16u : 5u;
        }
        smk_led(i, c, m);
    }
}
