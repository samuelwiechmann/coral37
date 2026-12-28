/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* Remote mode on the SMK-37: this panel as the FM-1's, so that every host that knows an FM-1 can use it. Included by
 * cf_remote.c (its main-loop side only). The map is RemoteFM1's own SMK-37 build's (its docs/SMK37.md, 0.3.1-smk37.3):
 *
 *   keys F3..G5         the FM-1's 27 keys, with their velocity when the host asks for it (TOUCH)
 *   pads 1..16          the FM-1's 16 white keys in reading order, with the pad's velocity; their lights are those keys'
 *   the 12 buttons      by place; OCTAVE by name; < and > one click of SELECT; K1 MASTER, K2..K4 SELECT, ALGORITHM,
 *                       PRESETS, K5..K8 and the faders KNOB 1..4 (a fader: a click every 4 steps)
 *   everything else     MIDI to the host's firmware (MIDI_IN, channel 1): the ten outer keys, pitch bend, CC 1, CC 64,
 *                       KNOB BANK and FADER BANK CC 110 and 111
 *
 * The twin: the host is Coral37 itself (the desk page). It needs this panel as it is, not as an FM-1's, so three
 * messages of our own go beside RemoteFM1's, numbered far from them; a host that asks an older version gets no answer:
 *
 *   70  1, ms (2 bytes)  begin; the screen and the lights stay until the host sends its own. 0: end
 *   71  1, 4 faders      the answer to 1: the version of this, where the faders stand (0 .. 127)
 *   72  3 + 48 bytes     the lights: a bit a button, in the panel's order; red, green, blue a pad, as padled_set's
 *   73  1, ms / 2 / 0    follow: keyboard plays and draws, sends hands and 75; 2 sign of life; 0 end
 *   74  1, 4 faders      the answer to 73 1: version, fader places (0 .. 127)
 *   75  18 bytes         follow status, four times a second (CPU load, voices, screen, sounds, tempo, flags, sheds)
 *
 * What the hands do goes out as while playing (cf_smkp.c: channels 14 and 13); TILES draws, FRAME_ACK answers.
 *
 * rsm.in is what cf_remote.c reads in place of fm1_in, in the FM-1's numbers. */
#define RSM_KEEPALIVE_MS 5000u                   /* a host that says "never" ends too: it sends LEDS every second */
static struct {
    struct { uint32_t notes, notes_pressed, buttons, pressed, released; int16_t enc_steps[7]; } in;
    uint32_t keys, mute;                         /* held: the keybed's 27; the buttons that wait to be let go */
    uint16_t pads;
    uint8_t bank, vel[27], at[4];                /* KNOB BANK, FADER BANK said; the last velocities; the faders' places */
    uint16_t lv[3];                              /* pitch, mod, pedal as said; when */
    uint32_t lv_ms[3];
    int32_t master;                              /* the volume to come back to */
} rsm;
static void cf_remote_midi_in(uint32_t pkt);
static void cfr_wr16(uint8_t *p, uint32_t value);
static void cfr_send(uint8_t cmd, const uint8_t *body, uint32_t size);
static void cf_remote_end(void);

/* the protocol's LEDS: a byte a matrix column, bit = row; the FM-1's matrix (hal/fm1_input.h FM1_KEYMAP), 14 + k a key */
static const int8_t RSM_MAT[4][11] = {
    {5, 11, 4, 10, 3, 9, 2, 8, -1, -1, -1}, {34, 35, 36, 37, 38, 40, 39, 13, 7, 6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33}, {0, 1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
};
static void rsm_leds(const uint8_t *body)        /* 0: all off */
{
    uint32_t r, c, p;
    for (p = 0; p < SMK_NLED; p++)
        fm1_led[p] = 0;
    for (p = 0; p < SMK_NPAD; p++)
        padled_set(p, 0, 0, 0);
    if (!body)
        return;
    for (r = 0; r < 4u; r++)
        for (c = 0; c < 11u; c++) {
            int id = RSM_MAT[r][c];
            uint32_t bit = 2u << r;              /* (row bit 0 is the encoders') */
            uint32_t m = body[c] & bit ? 100u : (body[11u + c] | body[22u + c]) & bit ? 24u : body[33u + c] & bit ? 7u : 0u;
            if (id >= 0 && id < 14)
                fm1_led[SMK_BTN_OCT_DN + id] = m == 100u;
            for (p = 0; id >= 14 && m && p < SMK_NPAD; p++)
                if (SMK_WHITE_NOTE[p] == id - 14)
                    padled_set(p, (uint8_t)m, (uint8_t)(m * 9u / 10u), (uint8_t)(m * 2u / 3u));
        }
    if (body[44] & 1u)
        fm1_led[SMK_BTN_PLAY] = 1;               /* (PLAY's green) */
}

static void rsm_drain(void)
{
    while (smk_pad_take() >= 0 || smk_extkey_take() >= 0)
        ;
}
static void rsm_new(void)                        /* a new host: nothing is held (what is does nothing until it is let
                                                  * go), the wheels and the pedal rest (else they are said) */
{
    memset(&rsm.in, 0, sizeof rsm.in);
    rsm.keys = rsm.pads = 0;
    rsm.mute = fm1_in.buttons;
    rsm.bank = 0;
    rsm.lv[0] = 8192;
    rsm.lv[1] = rsm.lv[2] = 0;
}
static void rsm_begin(void)
{
    uint32_t i;
    if (pnl_ctl)
        smk_ctl_set(0);
    smk_quiet();
    smk_ck.on = 0;
    memset(&rsm, 0, sizeof rsm);
    for (i = 0; i < 4u; i++)
        rsm.at[i] = fm1_in.fader[i];
    for (i = 0; i < FM1_NENC; i++)
        if (i != SMK_ENC_MASTER)
            (void)fm1_enc_take(i);
    (void)fm1_input_edges(0);
    rsm.master = smk_master;
    rsm_new();
    rsm_drain();
}
static void rsm_end(void)                        /* back to playing: what is held does nothing until it is let go */
{
    uint32_t i;
    rsm_drain();
    for (i = 0; i < FM1_NENC; i++)
        (void)fm1_enc_take(i);
    (void)fm1_input_edges(0);
    smk_master = rsm.master;
    smk_long.btn = 0;
    smk_name_new = 1;
    pnl_forget();
    tx_fresh = 1;                                /* (the wheels, the pedal and the mode are said again) */
    cu.idle_ms = 0;
    smk_show(cf_remote_twin ? "Page" : "Remote", cf_remote_twin ? "Closed" : "Ended", -1);
    cf_remote_twin = 0;
}

static void rsm_key(uint32_t k, uint32_t vel, uint32_t was)
{
    uint32_t bit = 1u << k, now = rsm.keys;
    uint32_t p;
    for (p = 0; p < SMK_NPAD; p++)
        if ((rsm.pads >> p) & 1u)
            now |= 1u << SMK_WHITE_NOTE[p];
    rsm.in.notes = now;
    if (vel && !(was & bit)) {
        rsm.vel[k] = (uint8_t)(vel > 127u ? 127u : vel);
        rsm.in.notes_pressed |= bit;
    }
}
/* key k of the FM-1 was let go and that is not said yet: its next press waits, or the host would miss both */
static int rsm_wait(uint32_t k, uint32_t vel, uint32_t said)
{
    return vel && !tx_stall && ((said & ~rsm.in.notes) >> k & 1u);
}
static void rsm_poll(uint32_t now, uint32_t said)   /* said: the keys the host has as held */
{
    static const uint8_t ENC[FM1_NENC] = {0xFF, 0, 1, 6, 2, 3, 4, 5};   /* K1..K8: the FM-1's matrix encoders */
    uint32_t b, p, i, v;
    while (smk_padq_r != smk_padq_w) {
        uint32_t e = smk_padq_buf[smk_padq_r], pad = (e >> 8) & 15u, was = rsm.in.notes;
        if (rsm_wait(SMK_WHITE_NOTE[pad], e & 0xFFu, said))
            break;
        (void)smk_pad_take();
        rsm.pads = (uint16_t)((rsm.pads & ~(1u << pad)) | ((e & 0xFFu) != 0u) << pad);
        rsm_key(SMK_WHITE_NOTE[pad], e & 0xFFu, was);
    }
    while (smk_extq_r != smk_extq_w) {
        uint32_t e = smk_extq[smk_extq_r], k = e >> 8, vel = e & 0xFFu, was = rsm.in.notes;
        if (k - SMK_KEY_F3 < 27u && rsm_wait(k - SMK_KEY_F3, vel, said))
            break;
        (void)smk_extkey_take();
        if (k - SMK_KEY_F3 < 27u) {
            k -= SMK_KEY_F3;
            rsm.keys = vel ? rsm.keys | 1u << k : rsm.keys & ~(1u << k);
            rsm_key(k, vel, was);
        } else {
            cf_remote_midi_in((vel ? 0x9009u : 0x8008u) | (48u + k) << 16 | (vel > 127u ? 127u : vel) << 24);
        }
    }
    p = fm1_input_edges(0);
    rsm.mute &= fm1_in.buttons;
    b = fm1_in.buttons & ~rsm.mute;
    rsm.in.buttons = b >> SMK_BTN_OCT_DN;
    rsm.in.pressed |= p >> SMK_BTN_OCT_DN;
    v = (b | p) & 3u;
    for (i = 0; i < 2u; i++)
        if (((v ^ rsm.bank) >> i) & 1u)
            cf_remote_midi_in(0xB00Bu | (110u + i) << 16 | ((v >> i) & 1u ? 127u : 0u) << 24);
    rsm.bank = (uint8_t)v;
    rsm.in.enc_steps[0] = (int16_t)(rsm.in.enc_steps[0] + (int)((p >> SMK_BTN_RIGHT) & 1u) - (int)((p >> SMK_BTN_LEFT) & 1u));
    for (i = 1; i < FM1_NENC; i++)
        rsm.in.enc_steps[ENC[i]] = (int16_t)(rsm.in.enc_steps[ENC[i]] + fm1_enc_take(i));
    for (i = 0; i < 4u; i++) {
        int d = (int)fm1_in.fader[i] - rsm.at[i];
        rsm.in.enc_steps[2u + i] = (int16_t)(rsm.in.enc_steps[2u + i] + d / 4);
        rsm.at[i] = (uint8_t)(rsm.at[i] + d / 4 * 4);
    }
    for (i = 0; i < 3u; i++) {
        v = i == 0u ? (uint32_t)((int32_t)smk_wh.bend + 8192) : i == 1u ? smk_wh.mod : smk_pedal_on ? 127u : 0u;
        if (v == rsm.lv[i] || now - rsm.lv_ms[i] < 6u)
            continue;
        rsm.lv[i] = (uint16_t)v;
        rsm.lv_ms[i] = now;
        cf_remote_midi_in(i == 0u ? 0xE00Eu | (v & 0x7Fu) << 16 | (v >> 7) << 24 : 0xB00Bu | (i == 1u ? 1u : 64u) << 16 | v << 24);
    }
}

/* ---------------------------------------------------------------- the twin --- */
static void rsm_twin_begin(void)                 /* after cfr_start: what is held says nothing until it is let go */
{
    pnl_forget();
    pnl.btn = 0;
    tx_fresh = 1;                                /* (the mode, the wheels and the pedal are said) */
}
static void rsm_twin_lights(const uint8_t *b)
{
    uint32_t i;
    for (i = 0; i < FM1_NBTN; i++)
        fm1_led[i] = (b[i >> 3] >> (i & 7u)) & 1u;
    for (i = 0; i < SMK_NPAD; i++)
        padled_set(i, b[3u + i * 3u], b[4u + i * 3u], b[5u + i * 3u]);
}
static void rsm_twin_poll(uint32_t now)          /* the faders, the wheels, K1 and the pressure: cr_smk_frame */
{
    int32_t e;
    uint32_t i;
    cu.now = now;
    while (pnl_room() && (e = smk_pad_take()) >= 0)
        pnl_pad((uint32_t)e >> 8 & 15u, (uint32_t)e & 0xFFu);
    while (pnl_room() && (e = smk_extkey_take()) >= 0)
        pnl_key((uint32_t)e >> 8, (uint32_t)e & 0xFFu);
    if (!pnl_room())
        return;                                  /* (nobody reads: the page is gone, and the time runs out) */
    pnl_buttons(fm1_input_edges(0));
    for (i = 1; i < FM1_NENC; i++)
        (void)smk_enc_take(i);
}

/* -------------------------------------------------------------- follow --- */
/* The keyboard plays and draws as always; the page on the computer runs beside it with the same hands (cf_smkp.c
 * SMK_HANDS) and receives 0x75 four times a second. cf_remote_active stays 0 */
static struct {
    uint8_t on;
    uint16_t keepalive;
    uint32_t last_rx, last_tx, usb_epoch;
    uint32_t steals0, shed0;
} smk_fol;

static void fol_end(void)
{
    smk_fol.on = smk_fol_on = 0;
}
static void fol_begin(uint32_t keepalive)
{
    uint8_t at[5] = {1, fm1_in.fader[0], fm1_in.fader[1], fm1_in.fader[2], fm1_in.fader[3]};
    uint32_t i;
    cf_remote_end();
    smk_same();
    rsm_drain();
    for (i = 1; i < FM1_NENC; i++)
        (void)fm1_enc_take(i);
    (void)fm1_input_edges(0);
    pnl_forget();
    pnl.btn = 0;
    tx_fresh = 1;
    if (!keepalive)
        keepalive = RSM_KEEPALIVE_MS;
    smk_fol.on = smk_fol_on = 1;
    smk_fol.keepalive = (uint16_t)keepalive;
    smk_fol.last_rx = smk_fol.last_tx = fm1_ms;
    smk_fol.usb_epoch = cf_remote_usb_epoch;
    smk_fol.steals0 = voice_steals;
    smk_fol.shed0 = shed_count;
    cfr_send(CFR_FOL_R, at, sizeof at);
}
static void fol_stat(void)
{
    uint8_t b[18];
    uint32_t half_us = HALF_FRAMES * 1000000u / FS;
    uint32_t avg = song.cpu_q8 * 100u / 256u;
    uint32_t peak = cpu_last.max_all_us * 100u / half_us;
    uint32_t late = cpu_last.late;
    uint32_t st = voice_steals - smk_fol.steals0;
    uint32_t sh = shed_count - smk_fol.shed0;
    uint32_t p, i, nv = 0;
    int at[5];
    for (p = 0; p < NSND; p++)
        for (i = 0; i < NVOICE; i++)
            nv += trk[p].v[i].active != 0;
    smk_at(at);
    b[0] = 1;
    b[1] = (uint8_t)(avg > 255u ? 255u : avg);
    b[2] = (uint8_t)(peak > 255u ? 255u : peak);
    cfr_wr16(b + 3, late > 0xFFFFu ? 0xFFFFu : late);
    b[5] = (uint8_t)(nv > 255u ? 255u : nv);
    cfr_wr16(b + 6, st > 0xFFFFu ? 0xFFFFu : st);
    b[8] = (uint8_t)at[0];
    cfr_wr16(b + 9, (uint32_t)at[1]);
    cfr_wr16(b + 11, (uint32_t)at[2]);
    cfr_wr16(b + 13, (uint32_t)at[3]);
    b[15] = (uint8_t)at[4];
    cfr_wr16(b + 16, sh > 0xFFFFu ? 0xFFFFu : sh);
    cfr_send(CFR_FOL_STAT, b, sizeof b);
}
static void fol_tick(uint32_t now)
{
    if (!usb.config || usb.suspended || cf_remote_usb_epoch != smk_fol.usb_epoch ||
        now - smk_fol.last_rx >= smk_fol.keepalive) {
        fol_end();
        return;
    }
    if (now - smk_fol.last_tx >= 250u && pnl_room() && CFR_SX_ROOM(10u)) {
        fol_stat();
        smk_fol.last_tx = now;
    }
}
