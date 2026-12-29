/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* Coral37 on the desk: the SMK-37's firmware in the browser (emu_web.c, BOARD_SMK37), played by the keyboard itself over
 * USB MIDI or by the mouse. Built by build_desk.sh; the page is desk.
 *
 * Two things beside emu_web.c's panel:
 *  - What the hands do comes in as it was read by the keyboard (its velocity, its knob clicks), so it goes in behind the
 *    model of the contacts, the pads' peak and the quadrature: those have been waited for once already.
 *  - desk_state: what every control does now, in words, from the same tables the firmware's own screens use. */
#include <stdint.h>
static uint32_t desk_late;                       /* samples a player hears the music late (Bluetooth): what is recorded
                                                  * goes that much back (cf_round.c, cf_seqp.c; keys: desk_key) */
#define SMK_LATE desk_late
#define EMU_WIDE
#include <math.h>
#include "emu_web.c"

/* ---------------------------------------------------------------- how loud --- */
/* The keyboard has an amplifier behind its sound, a computer plays it as it is: at 20 % it was about 30 dB under a video.
 * So here the volume is another line: its low half much louder, its top 7.5 dB, and a 64-sample (1.5 ms) lookahead
 * limiter: two-block running max of log attenuation, 64-sample moving average for smooth attack, ~0.2 s release, 0.89 cap */
#define DK_LIM_N 64u
static float dk_gain = 1.0f;
static struct {
    float dl[DK_LIM_N], dr[DK_LIM_N];            /* 64-sample stereo lookahead delay */
    float blk[DK_LIM_N], suf[DK_LIM_N];          /* two-block running max of needed attenuation */
    float ma[DK_LIM_N];                          /* 64-sample moving average of release envelope */
    float cur, env, sum;                         /* current block max, release envelope, sum of ma[] */
    uint32_t pos;                                /* 0 .. DK_LIM_N - 1 */
} dk_lim;
WEB_EXPORT void desk_render(uint32_t n)
{
    float m = (float)song.master_q12 * (1.0f / 4092.0f), to = m > 1e-5f ? 2.37f * powf(m, -0.45f) : 0.0f, d;
    uint32_t i;
    n = n > 1024u ? 1024u : n;
    web_render(n);
    d = n ? (to - dk_gain) / (float)n : 0.0f;
    for (i = 0; i < n; i++) {
        uint32_t p = dk_lim.pos;
        float l = out_l[i] * dk_gain, r = out_r[i] * dk_gain;
        float a = fabsf(l) > fabsf(r) ? fabsf(l) : fabsf(r);
        float att = a > 0.89f ? logf(a * (1.0f / 0.89f)) + 1e-5f : 0.0f;
        float g = dk_lim.sum > 0.0f ? expf(-dk_lim.sum * (1.0f / (float)DK_LIM_N)) : 1.0f;
        float w;
        dk_gain += d;
        out_l[i] = dk_lim.dl[p] * g;
        out_r[i] = dk_lim.dr[p] * g;
        dk_lim.dl[p] = l;
        dk_lim.dr[p] = r;
        dk_lim.blk[p] = att;
        if (att > dk_lim.cur)
            dk_lim.cur = att;
        w = p + 1u < DK_LIM_N && dk_lim.suf[p + 1u] > dk_lim.cur ? dk_lim.suf[p + 1u] : dk_lim.cur;
        dk_lim.env *= 1.0f - 1.0f / 8820.0f;
        if (dk_lim.env < 1e-6f)
            dk_lim.env = 0.0f;
        if (w > dk_lim.env)
            dk_lim.env = w;
        dk_lim.sum += dk_lim.env - dk_lim.ma[p];
        dk_lim.ma[p] = dk_lim.env;
        if (dk_lim.sum < 0.0f)
            dk_lim.sum = 0.0f;
        if (++p == DK_LIM_N) {
            uint32_t k = DK_LIM_N - 1u;
            float s = dk_lim.ma[k], mx = dk_lim.blk[k];
            dk_lim.suf[k] = mx;
            while (k--) {
                if (dk_lim.blk[k] > mx)
                    mx = dk_lim.blk[k];
                dk_lim.suf[k] = mx;
                s += dk_lim.ma[k];
            }
            dk_lim.sum = s;
            dk_lim.cur = 0.0f;
            p = 0;
        }
        dk_lim.pos = p;
    }
}

/* ---------------------------------------------------------------- the hands --- */
WEB_EXPORT void desk_late_ms(uint32_t ms) { desk_late = (ms > 400u ? 400u : ms) * (FS / 1000u); }
WEB_EXPORT void desk_key(uint32_t k, uint32_t vel)   /* 0..36 = C3..C6; vel 0: let go */
{
    if (k >= FM1_NKEY || (!vel && !((fm1_in.keys >> k) & 1u)))
        return;
    if (vel)
        fm1_in.ks_t1[k] = fm1_ticks() - desk_late / (FS / 1000u) * 1000u * FM1_TICKS_PER_US;
    smk__key_event(k, vel > 127u ? 127u : vel);
}
WEB_EXPORT void desk_pad(uint32_t p, uint32_t vel)   /* 0..7 the top row, 8..15 the bottom one */
{
    if (p >= SMK_NPAD)
        return;
    if (vel) {
        if (fm1_in.pad_st[p])
            smk__padq(p, 0);
        emu_smk.pad_raw[p] = (uint16_t)(fm1_in.pad_base[p] + 200u);
        fm1_in.pad_st[p] = 0x80;
        fm1_in.pad_low[p] = 0;
        smk__padq(p, vel > 127u ? 127u : vel);
    } else if (fm1_in.pad_st[p]) {
        emu_smk.pad_raw[p] = fm1_in.pad_base[p];
        fm1_in.pad_st[p] = fm1_in.pad_press[p] = 0;
        smk__padq(p, 0);
    }
}
WEB_EXPORT void desk_press(uint32_t p, uint32_t v)   /* how hard a held pad is pressed (smk__pad's own scale) */
{
    uint32_t raw = v < 32u ? v * 16u : 512u + (v - 32u) * 4u;
    if (p < SMK_NPAD && fm1_in.pad_st[p] == 0x80u)
        emu_smk.pad_raw[p] = (uint16_t)(raw < fm1_in.pad_base[p] + 30u ? fm1_in.pad_base[p] + 30u : raw);
}
WEB_EXPORT void desk_knob(uint32_t e, int32_t n)
{
    if (e < FM1_NENC)
        fm1_in.enc_steps[e] = (int16_t)(fm1_in.enc_steps[e] + n);
}
/* a part of a step, as the decoder counts it: four counts a click (the firmware's list of sounds goes with them) */
WEB_EXPORT void desk_turn(uint32_t e, int32_t q)
{
    int32_t c;
    if (e >= FM1_NENC)
        return;
    c = fm1_in.enc_cnt[e] + q;
    fm1_in.enc_steps[e] = (int16_t)(fm1_in.enc_steps[e] + c / SMK_ENC_DIV);
    fm1_in.enc_cnt[e] = (int16_t)(c % SMK_ENC_DIV);
    smk_enc_rest[e] = 0;
}
WEB_EXPORT void desk_volume(uint32_t pc) { smk_master = (int32_t)((pc > 100u ? 100u : pc) * 1023u + 99u) / 100; }   /* (at the start: the page keeps its own) */
WEB_EXPORT void desk_fader(uint32_t i, uint32_t v)
{
    if (i >= 4u)
        return;
    v = v > 127u ? 127u : v;
    emu_smk.fader_raw[i] = fm1_in.fad_hist[i][0] = fm1_in.fad_hist[i][1] = fm1_in.fad_raw[i] = (uint16_t)(v * 8u + 4u);
    fm1_in.fad_acc[i] = (uint16_t)(emu_smk.fader_raw[i] * 16u);
    fm1_in.fader[i] = (uint8_t)v;
}
WEB_EXPORT void desk_fader_rest(uint32_t i, uint32_t v)   /* where it stands, said by the keyboard: it was not moved */
{
    if (i < 4u) {
        desk_fader(i, v);
        smk_fad_at[i] = (int16_t)fm1_in.fader[i];
    }
}
/* the wheels from their values: the reading that gives them (smk_wheels.h: the rest 535 +- its span; up is lower for the
 * modulation wheel, its zero 629, its full end 485) */
WEB_EXPORT void desk_bend(int32_t b)             /* -8192 .. 8191 */
{
    int32_t s = SMKW_SPAN - SMKW_DEAD - SMKW_END, r = !b ? 0 : b > 0 ? SMKW_DEAD + (b * s + 4095) / 8191 : -SMKW_DEAD + (b * s - 4096) / 8192;
    emu_smk.wheel_raw[0] = (uint16_t)(535 + r);
}
WEB_EXPORT void desk_mod(uint32_t v)             /* 0 .. 127 */
{
    int32_t s = 629 - SMKW_MOD_TOP - SMKW_DEAD - SMKW_END;
    v = v > 127u ? 127u : v;
    emu_smk.wheel_raw[1] = (uint16_t)(v ? 629 - SMKW_DEAD - ((int32_t)v * s + 126) / 127 : 629);
}
WEB_EXPORT void desk_pedal(int on) { emu_smk.pedal_raw = on ? 200 : 985; }
WEB_EXPORT void desk_all_off(void)               /* the cable is out: nothing stays held */
{
    uint32_t i;
    for (i = 0; i < FM1_NKEY; i++)
        desk_key(i, 0);
    for (i = 0; i < SMK_NPAD; i++)
        desk_pad(i, 0);
    for (i = 0; i < FM1_NBTN; i++)
        emu_smk_button(i, 0);
    desk_bend(0);
    desk_mod(0);
    desk_pedal(0);
}
WEB_EXPORT void desk_same(void) { smk_same(); }

/* ------------------------------------------------------------ what they do now --- */
static char dk[6144];
static uint32_t dk_n;
static void dk_c(char c) { if (dk_n + 1u < sizeof dk) dk[dk_n++] = c, dk[dk_n] = 0; }
static void dk_s(const char *s) { while (*s) dk_c(*s++); }
static void dk_q(const char *s)                  /* a JSON string (a sharp and a flat as such; the firmware's other signs: a blank) */
{
    dk_c('"');
    for (; *s; s++) {
        if (*s == '"' || *s == '\\')
            dk_c('\\');
        if ((unsigned char)*s == 0x80u || (unsigned char)*s == 0x81u)
            dk_s((unsigned char)*s == 0x80u ? "\\u266f" : "\\u266d");   /* (a sharp, a flat) */
        else
            dk_c((unsigned char)*s < 32u || (unsigned char)*s > 126u ? ' ' : *s);
    }
    dk_c('"');
}
static void dk_i(int32_t v) { char b[16]; kint(b, v, 0); if (b[0] == '+') dk_s(b + 1); else dk_s(b); }
static void dk_ctl(const char *name, const char *val, int bar)   /* ["name","value",bar], bar 0..255 or -1 */
{
    if (dk[dk_n - 1u] != '[')
        dk_c(',');
    dk_c('[');
    dk_q(name);
    dk_c(',');
    dk_q(val);
    dk_c(',');
    dk_i(bar);
    dk_c(']');
}
static void dk_num(const char *name, int v, const char *unit, int bar)
{
    char b[20];
    kint(b, v, unit);
    dk_ctl(name, b, bar);
}
static void dk_knob(uint32_t kn)                 /* 2..8, as cf_smk.c smk_knob takes them */
{
    char b[28];
    cf_knob_t o;
    if (smk_rd.on) {
        char v[14];
        int bar;
        const char *nm = smk_rd_info(kn - 1u, v, &bar);
        dk_ctl(nm, v, bar);
        return;
    }
    if (cu.scr != SCR_HOME && kn >= 5u) {
        memset(&o, 0, sizeof o);
        o.bar = -1;
        ui_knob_info((int)kn - 5, &o);
        dk_ctl(o.name, o.val, o.bar);
        return;
    }
    if (cu.scr == SCR_SAVE || (sq_screen(cu.scr) && kn > 4u)) {
        dk_ctl("", "", -1);
        return;
    }
    if (sq_screen(cu.scr)) {
        static const char *const ROW[4] = {"Chords", "Bass", "Layer", "Drums"};
        if (cu.scr == SCR_SQ) {
            int song = squ.pat == SQ_SONGPG;
            char p[2] = {(char)('A' + squ.pat % (int)SQ_NPAT), 0};
            if (kn == 3u)
                dk_ctl("Pattern", song ? "Song" : p, -1);
            else if (song || kn == 2u)
                dk_ctl(song ? "Place" : "Row", song ? "" : ROW[squ.trk & 3], -1);
            else if (squ.trk == SQ_DRUMS)
                dk_ctl("Kit", sq_empty(sq_cur()) ? "-" : sq_kit_name(sq_cur()), -1);
            else
                dk_ctl("Sound", sq_snd_name(squ.pat, squ.trk == SQ_LAYER ? CF_PART_LAYER : squ.trk == SQ_BASS ? CF_PART_BASS : CF_PART_CHORD), -1);
        } else if (kn == 2u) {
            if (squ.nofr)
                dk_ctl("Step", "-", -1);
            else
                dk_num("Step", squ.step + 1, 0, -1);
        } else if (kn == 3u) {
            if (squ.trk == SQ_DRUMS)
                dk_ctl("Drum", sq_lane_name(squ.lane), -1);
            else
                dk_num("Line", squ.bar + 1, 0, -1);
        } else {
            dk_ctl("Row", ROW[squ.trk & 3], -1);
        }
        return;
    }
    if (cu.scr == SCR_DRUM && kn == 3u) {
        dk_ctl("Rhythm", DM_RHY[dm_cur()].name, -1);
        return;
    }
    if (kn == 2u && cu.scr == SCR_EDIT) {
        str_cpy(b, cfe_page_title(cu.edit_part, cu.edit_sec, cu.page[SCR_EDIT]), sizeof b);
        if (b[0] && b[str_len(b) - 1u] == '+')   /* ("OSC 1+": its second page) */
            b[str_len(b) - 1u] = 0;
        dk_ctl("Page", b, -1);
        return;
    }
    if ((kn == 2u && (cu.scr == SCR_GLO || cu.scr == SCR_FX)) || (kn == 4u && cu.scr == SCR_GLO)) {   /* (cf_smk.c smk_knob) */
        static const char *const PG[8] = {"Pads, colors", "MIDI", "Channels", "Play", "Start, reset", "Expression", "Voicing", "Hardware"};
        if (cu.scr == SCR_GLO)
            dk_ctl("Page", PG[cu.page[SCR_GLO] % 8u], -1);
        else
            dk_ctl("Effect", CFX_NAME[cs.fx.order[cu.fx_pos % CFX_N] % CFX_N], -1);
        return;
    }
    if (cu.scr != SCR_HOME || !smk_kbank)
        switch (kn) {
        case 2:
            smk_scale_name(b, sizeof b);
            dk_ctl("Scale", cs.chord.quantize == CF_Q_OFF ? "Off" : b, -1);
            return;
        case 3: dk_ctl("Bass sound", cf_snd[CF_PART_BASS].name, -1); return;
        case 4: dk_ctl("Sound", cf_snd[CF_PART_CHORD].name, -1); return;
        case 5: dk_num("Voicing", cf_voicing_steps, 0, (cf_voicing_steps + 12) * 255 / 24); return;
        case 6:
            if (trk[CF_PART_CHORD].p[P_GLIDE])
                dk_num("Glide", (int)cfp_glide_ms(), " ms", trk[CF_PART_CHORD].p[P_GLIDE] * 2);
            else
                dk_ctl("Glide", "Off", 0);
            return;
        case 7:
            kpc(b, cs.chord.tonic);
            dk_ctl("Key", b, -1);
            return;
        default: dk_num("Tempo", cs.bpm, " BPM", (cs.bpm - 30) * 255 / 270); return;
        }
    switch (kn) {
    case 2: dk_ctl("Arp pattern", CF_ARP_NAME[cs.arp.mode % CF_ARP_NMODES], -1); break;
    case 3: dk_ctl("Arp speed", CF_ARP_RATE[cs.arp.rate], -1); break;
    case 4: dk_num("Arp octaves", cs.arp.oct, 0, (cs.arp.oct - 1) * 85); break;
    case 5: dk_num("Arp length", cs.arp.gate, "%", (cs.arp.gate - 20) * 255 / 80); break;
    case 6:
    case 7:
        cf_env_fmt(b, kn == 6u ? 0 : 3, cf_env_get(CF_PART_CHORD, kn == 6u ? 0 : 3));
        dk_ctl(kn == 6u ? "Attack" : "Release", b, -1);
        break;
    default: dk_ctl("Drum kit", SQ_KITS[dm_kit(dm_cur()) % SQ_NKIT].name, -1); break;
    }
}
static void dk_fader(uint32_t i)
{
    uint32_t e = smk_fx_of(i), v;
    if (smk_rd.on) {
        char t[14];
        int bar;
        const char *nm = smk_rd_info(8u + i, t, &bar);
        dk_ctl(nm, t, bar);
        return;
    }
    if (e == 0xFFu) {
        dk_ctl("", "", -1);
        return;
    }
    if (e >= 0xF0u) {
        const char *nm = smk_vol(e - 0xF0u, &v);
        v = v * 100u / 127u;
        dk_num(nm, (int)v, "%", (int)(v * 255u / 100u));
        return;
    }
    if (cu_in_seq() && squ.pat < SQ_NPAT && smk_row_fx(e) < SQX_N) {
        char t[20];
        str_cpy(t, SQ_TRK_NAME[squ.trk & 3], sizeof t);
        str_cpy(t + str_len(t), " ", 2);
        str_cpy(t + str_len(t), CFX_SHORT[e], 5);
        v = sq_fx[squ.pat][squ.trk][smk_row_fx(e)] * 100u / 31u;
        dk_num(t, (int)v, "%", (int)(v * 255u / 100u));
        return;
    }
    v = e == CFX_FILTER ? smk_lpf_pc(&cs.fx) : (uint32_t)cs.fx.v[e][e == CFX_DIST ? 0 : 2];
    if (!cs.fx.on)
        dk_ctl(CFX_NAME[e], "Off", 0);
    else
        dk_num(CFX_NAME[e], (int)v, "%", (int)(v * 255u / 100u));
}
static void dk_pad(uint32_t p)
{
    static const char *const CH[8] = {"DIM", "MIN", "MAJ", "SUS", "6", "m7", "M7", "9"},
        *const DR[8] = {"KICK", "SNARE", "CLAP", "HAT", "OPEN", "TOM", "RIM", "BELL"};
    uint32_t q = smk_pad_role(p);
    char b[8];
    if (smk_rd.on) {
        if (q < 8u) {
            kint(b, (int)q + 1, 0);
            dk_ctl(b, "step", -1);
        } else {
            dk_ctl(q < 12u ? DR[q - 8u] : SMK_RD_NAME[q - 12u], "", -1);
        }
    } else if (cu.scr == SCR_EDIT && !smk_ck.on && q < 10u) {
        dk_ctl(q == 8u ? "CHORDS" : q == 9u ? "BASS" : cfe_key_name(cu.edit_part, q), "", -1);
    } else if (smk_pna.on) {
        char a[4];
        cf_pc_name((int)(smk_pn_note(p) % 12u), &cu_spell, a);
        for (q = 0; a[q]; q++)                   /* (the signs as letters: the page has no pixel font) */
            a[q] = a[q] == (char)0x80 ? '#' : a[q] == (char)0x81 ? 'b' : a[q];
        dk_ctl(a, "note", -1);
    } else if (smk_sq_steps()) {
        if (squ.d16 || q < 8u) {
            kint(b, (int)(squ.d16 ? p : (squ.step & ~7u) + q) + 1, 0);
            dk_ctl(b, "step", -1);
        } else {
            dk_ctl(DR[q - 8u], "", -1);
        }
    } else if (q < 8u && smk_sq_pats()) {
        b[0] = (char)('A' + q);
        b[1] = 0;
        dk_ctl(b, squ.pat == SQ_SONGPG ? "add" : "pattern", -1);
    } else if (q < 8u) {
        dk_ctl(CH[q], "", -1);
    } else if (q >= 12u && smk_pet() && !sq_screen(cu.scr) && cf_sn.sq_rec == 0xFFu) {
        dk_ctl(SMK_PET[trk[CF_PART_CHORD].p[P_E0] & 1][q - 12u], "", -1);
    } else if (q == 15u && smk_piano()) {
        dk_ctl("SUSTAIN", "", -1);
    } else {
        dk_ctl(DR[q - 8u], "", -1);
    }
}
/* a number of the state, by name; a row of them */
static void dk_nv(const char *k, int v)
{
    dk_s(k);
    dk_i(v);
}
static void dk_row(const char *k, const int *v, uint32_t n)
{
    uint32_t i;
    dk_s(k);
    dk_c('[');
    for (i = 0; i < n; i++) {
        if (i)
            dk_c(',');
        dk_i(v[i]);
    }
    dk_c(']');
}
/* the sequencer, the round and the tour: what the page's lessons look at. ev: the pattern shown, its chords, bass notes,
 * layer notes, drum hits */
static void dk_seq(void)
{
    const sq_pat_t *p = &sq_st.pat[squ.pat % SQ_NPAT];
    int v[SQ_SONG], shown = squ.pat < SQ_NPAT && !sq_empty(p), hits = 0;
    uint32_t i, l, b;
    dk_nv(",\"seq\":{\"pat\":", squ.pat);
    for (i = 0; i < SQ_NPAT; i++)
        v[i] = sq_has(i);
    dk_row(",\"full\":", v, SQ_NPAT);
    dk_nv(",\"rec\":", sqk.on || cf_sn.sq_rec != 0xFFu);
    dk_nv(",\"count\":", cf_sn.sq_rec != 0xFFu && cf_sn.sq_cin != 0u);
    dk_nv(",\"play\":", cf_sn.sq_on != 0);
    dk_nv(",\"bars\":", shown ? (int)sq_len(p) : 0);
    dk_nv(",\"trk\":", squ.trk);
    dk_nv(",\"bar\":", squ.bar);
    dk_nv(",\"step\":", squ.step);
    dk_nv(",\"lane\":", squ.lane);
    dk_nv(",\"nofr\":", squ.nofr);
    dk_nv(",\"d16\":", squ.d16);
    for (i = 0; i < 8u; i++) {
        uint32_t h = shown ? p->hit[SMK_PAD_LANE[i]][squ.bar % SQ_BARS] : 0u;
        v[i] = (int)((h | h >> 16) & 0xFFFFu);
    }
    dk_row(",\"hits\":", v, 8);
    for (l = 0; shown && l < SQ_NLANE; l++)
        for (b = 0; b < SQ_BARS; b++)
            hits += __builtin_popcount((p->hit[l][b] | p->hit[l][b] >> 16) & 0xFFFFu);
    for (i = 0; i < 3u; i++)
        v[i] = shown ? sq_count(p, i) : 0;
    v[3] = hits;
    dk_row(",\"ev\":", v, 4);
    for (i = 0; i < sq_st.song.n && i < SQ_SONG; i++)
        v[i] = sq_st.song.pat[i];
    dk_row(",\"song\":", v, i);
    dk_nv(",\"songplay\":", cf_sn.sq_on && cf_sn.sq_song);
    for (i = l = b = 0; i < RND_N; i++)
        l += rnd.t[i].n != 0u;
    for (i = 0; i < 2u * RND_N; i++)
        b += (rnd.d[i][0].vel != 0u) + (rnd.d[i][1].vel != 0u) + (rnd.d[i][2].vel != 0u) + (rnd.d[i][3].vel != 0u);
    dk_nv("},\"round\":{\"n\":", (int)l);
    dk_nv(",\"d\":", (int)b);
    dk_nv("},\"tour\":", tour.step > TOUR_N ? 0 : tour.step);
}
/* everything at once, as JSON. leds: the 18 buttons; rgb: the pads' colours as the firmware sets them */
WEB_EXPORT const char *desk_state(void)
{
    uint32_t i;
    dk_n = 0;
    dk_s("{\"mode\":");
    dk_q(pnl_ctl ? "controller" : smk_ck.on ? "check" : smk_rd.on ? "round" : cu.scr == SCR_HOME ? "home" : SCR_NAME[cu.scr]);
    dk_s(",\"sound\":");
    dk_q(cf_snd[CF_PART_CHORD].name);
    dk_s(",\"knobs\":[");
    dk_num("Volume", (int)(smk_master * 100 / 1023), "%", (int)(smk_master * 255 / 1023));
    for (i = 2; i <= FM1_NENC; i++)
        dk_knob(i);
    dk_s("],\"faders\":[");
    for (i = 0; i < 4u; i++)
        dk_fader(i);
    dk_s("],\"pads\":[");
    for (i = 0; i < SMK_NPAD; i++)
        dk_pad(i);
    dk_s("],\"rgb\":[");
    for (i = 0; i < SMK_NPAD; i++) {
        dk_i((int32_t)emu_smk.pad_rgb[i]);
        if (i + 1u < SMK_NPAD)
            dk_c(',');
    }
    dk_s("],\"leds\":[");
    for (i = 0; i < FM1_NBTN; i++) {
        dk_i(fm1_led[i] != 0);
        if (i + 1u < FM1_NBTN)
            dk_c(',');
    }
    dk_c(']');
    {                                            /* the large keys in the scale's colours, as the small ones on the screen */
        static const uint8_t K[3] = {0, 1, 3};
        int v[12], c[3];
        uint8_t o[3];
        for (i = 0; i < 12u; i++)
            v[i] = (int)smk_key_tint((int)i);
        for (i = 0; i < 3u; i++) {
            smk_lift(o, smk_pal->kind[K[i]]);
            c[i] = o[0] << 16 | o[1] << 8 | o[2];
        }
        dk_row(",\"tint\":", v, 12u);
        dk_row(",\"tones\":", c, 3u);
        {                                        /* where each key goes, the keys that sound, the keys' names */
            int on[37];
            uint32_t n = 0;
            uint64_t lit = smk_keys_lit();
            for (i = 0; i < 12u; i++)
                v[i] = smk_key_to(12 + (int)i) - 12 - (int)i;
            dk_row(",\"go\":", v, 12u);
            for (i = 0; i < 37u; i++)
                if ((lit >> i) & 1u)
                    on[n++] = (int)i;
            dk_row(",\"on\":", on, n);
            on[0] = (int)smk_key_col();
            dk_row(",\"soft\":", on, 1u);
            dk_s(",\"staff\":[");              /* its columns: the length, sounding still, the notes */
            for (i = 0; i < smk_w.n; i++) {
                const smk_col8_t *w = &smk_w.c[i];
                on[0] = w->len & 3;
                on[1] = w->len >> 7;
                for (n = 0; n < w->n; n++)
                    on[n + 2u] = w->nt[n];
                dk_row(i ? "," : "", on, w->n + 2u);
            }
            dk_c(']');
            dk_s(",\"names\":[");
            for (i = 0; i < 12u; i++) {
                char a[4];
                if (cu_sp())
                    cf_pc_name((int)i, cu_sp(), a);
                else
                    ch_plain(i, 0, a);
                if (i)
                    dk_c(',');
                dk_q(a);
            }
            dk_c(']');
        }
    }
    dk_seq();
    {
        int at[5];
        smk_at(at);
        dk_row(",\"at\":", at, 5u);
    }
    dk_c('}');
    return dk;
}
WEB_EXPORT uint32_t desk_state_len(void) { return dk_n; }

/* ---------------------------------------------------------------- the music as a file --- */
/* a question of the backup's (cf_backup.c: 7D 46 4C, its number, what it asks), and its answer, F0 .. F7 */
static uint8_t desk_sx_buf[1024];
WEB_EXPORT uint8_t *desk_sx(void) { return desk_sx_buf; }
WEB_EXPORT uint32_t desk_sx_run(uint32_t n) { return n <= sizeof desk_sx_buf && crb_handle(desk_sx_buf, n) ? crb_n : 0u; }
WEB_EXPORT uint8_t *desk_sx_out(void) { return CRB_OUT; }
