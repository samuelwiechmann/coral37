/* SPDX-License-Identifier: GPL-3.0-only
 * CoralFlower: the UI's state and settings (the main loop's; the audio side is told through cf_out.c's queue).
 * Included after cf_out.c, cf_sound.c and flora; before cf_draw.c and cf_ui.c. */

/* ------------------------------------------------------------- screens --- */
enum {
    SCR_HOME = 0,  /* HOME: play mode */
    SCR_SEL,       /* SEL: the chord editor */
    SCR_ENV,       /* ENV: the envelope */
    SCR_BASS,      /* LFO: the bass editor */
    SCR_EDIT,      /* EDIT: the sound editor */
    SCR_GLO,       /* GLO: global settings */
    SCR_FX,        /* FX: effects */
    SCR_ARP,       /* ARP: the arpeggiator */
    SCR_SEQ,       /* SEQ: the metronome */
    SCR_SAVE,      /* SAVE */
    SCR_SQ,        /* SEQ again: the sequencer, a pattern's tracks or the song (cf_sequi.c) */
    SCR_SQED,      /* .. a track open: its steps */
    SCR_DRUM,      /* SEQ again, the METRONOME's carousel on it: the rhythm machine (0.6, cf_dmui.c) */
    SCR_N
};
static const char *const SCR_NAME[SCR_N] = {"HOME", "CHORD", "ENVELOPE", "BASS", "SOUND", "GLOBAL", "EFFECTS",
                                             "ARPEGGIO", "METRONOME", "SAVE", "SEQUENCER",
                                             "PATTERN", "RHYTHM MACHINE"};

/* themes: the one interface colour (GLO > Display > COLOR), a palette ramp, after the M-VAVE synths' panel
 * colours and a few more */
typedef struct { const char *name; uint8_t ramp; uint32_t light; } cf_theme_t;   /* light: another lightest step
                                                                                     * (0xRRGGBB), 0 = the ramp's */
static const cf_theme_t CF_THEMES[] = {
    {"Coral", FL_R_ROSE, 0}, {"Amber", FL_R_FIRE, 0}, {"Peach", FL_R_PEACH, 0},
    {"Lime", FL_R_LIME, 0xB0E34Cu},            /* (the lime ramp's top turned greener: the UI's own) */
    {"Jade", FL_R_JADE, 0x5BB42Fu},            /* (the jade ramp starts yellow-green: the leaf green instead) */
    {"Sky", FL_R_SEA, 0}, {"Orchid", FL_R_ORCHID, 0}, {"Bone", FL_R_SAND, 0}, {"Mist", FL_R_SAGE, 0},
};
#define CF_NTHEMES ((int)(sizeof CF_THEMES / sizeof CF_THEMES[0]))

/* ------------------------------------------------------------ settings --- */
/* everything the user sets and the unit keeps (cf_settings.c stores it) */
typedef struct {
    cf_chord_cfg_t chord;        /* algorithm, Quantize, Key, Scale, octave, the chord buttons' forms */
    uint16_t glide_ms;           /* HOME K4 */
    uint8_t glide_always;        /* GLO > Play: Always (from the last chord too) or Legato (held chords only) */
    uint8_t vel;                 /* the fixed velocity */
    uint8_t bass_on, octaver;
    int8_t bass_oct;
    uint8_t bass_level;          /* the bass part's P_LEVEL */
    uint8_t metro_level, beats;  /* SEQ: level 0..100, time signature (beats a bar) */
    uint16_t bpm;
    uint8_t accent;              /* the interface colour: a CF_THEMES index */
    uint8_t env_link;            /* ENV edits the chord and the bass part together */
    uint8_t midi_out, ch_chord, ch_bass;
    uint8_t lights;              /* key lights: 0 played only, 1 scale, 2 chord tones */
    uint8_t click;               /* the metronome's sound (cf_out.c CF_CLICKS) */
    uint8_t backdrop;            /* what is behind the plant (FL_BD_*, GLO > Display) */
    cf_fx_t fx;                  /* the effects chain: its order, what is on, the values (FX; cf_fx.c) */
    uint8_t at_levels;           /* former padding: three base-5 depths, tagged with bit 7 */
    uint16_t snd[2];             /* the parts' sounds: indices in the one row (cf_sound.c) */
    /* (new fields go here, at the end: cf_settings.c reads an older, shorter record and keeps the defaults past it) */
    uint8_t retrig;              /* a chord changed under held keys (GLO > Play > RETRIG): CF_RT_WAIT a chord button
                                  * there waits for the next root key, another root moves the sounding voices with no
                                  * new attack; CF_RT_MOVE a button moves them too, only the tones a chord adds start
                                  * (the behaviour before WAIT); CF_RT_STRIKE the new notes strike; CF_RT_CHORD
                                  * the whole new chord strikes, the shared tones too, gliding from the last chord */
    cf_arp_t arp;                /* the arpeggiator's settings (ARP; on / off is not kept: off at power-on) */
    /* four bytes that held 0.3.1's looper settings (unused since 0.4, kept as they were: BARS 0..4, MODE 0..1, QUANT
     * 0..2, COUNT-IN 0..1). 0.5 marks its record in the third (CF_SET_MARK05): a record without it is an older build's,
     * whose first two bytes are a looper's, not NOTES IN and the ARP (cf_settings.c cfs_sanitize). 0.4.x reads the
     * mark as a QUANT out of range and resets the four in its memory only; if it saves, 0.5 later finds no mark and
     * takes NOTES IN and the ARP at their defaults. The fourth holds IN CH since 0.5.1 */
    uint8_t notes_in;            /* GLO > MIDI > NOTES IN (0.5): CF_NI_KEYS, CF_NI_ROOTS, CF_NI_DIRECT */
    uint8_t arp_keep;            /* the arpeggiator was on: on again after a power-on (0.5, the owner: "Арпеджиатор бы
                                  * ещё было прикольно сохранять") */
    uint8_t mark;                /* CF_SET_MARK05 */
    uint8_t in_ch;               /* GLO > MIDI > IN CH (0.5.1): the channel NOTES IN's FM-1 keys and Roots listen to,
                                  * CF_INCH_ALL every channel (as 0.5, whose byte here was always 1: the looper's
                                  * COUNT-IN kept at 1), else CF_INCH_ALL + 1 + the channel 0..15 (the owner, 2026-10-26:
                                  * "Новая настройка IN CH"; a Digitakt's other tracks played chords, GitHub #2) */
    uint8_t clock_in;            /* GLO > MIDI > CLOCK: 0 Off; 1 In, MIDI clock's pulses run the beat; 2 Out, the unit sends its beat as MIDI clock */
    uint8_t boot_sound;          /* GLO > Display > BOOT SOUND: the chime with the intro */
    uint8_t level_chord, level_layer, level_drums;   /* the parts' P_LEVEL (the sequencer's tracks, K1; the bass's:
                                                      * bass_level) */
    uint8_t expression;          /* formerly alignment padding before snd_layer */
    uint16_t snd_layer;          /* the LAYER's sound (part 2): its index in the chord sounds' row; 0xFFFF: the default */
    uint8_t ch_layer, ch_drums;  /* GLO > Channels: the sequencer's LAYER and DRUMS out on MIDI, 0..15 */
    uint8_t seq_hint;            /* the SEQUENCER's hints shown once (0.4, cf_sequi.c SQH_*): bit 0 after the first
                                  * take from HOME, bit 1 HOME after it, bit 2 the first track opened by EDIT */
    uint8_t resume;              /* what PLAY on HOME plays after a power-on (0.4.2, the owner: "Как оставил";
                                  * cf_sequi.c sq_home_poll): CF_RESUME_ON | pattern 0..7, or CF_RESUME_ON |
                                  * CF_RESUME_SONG | the block the song's frame is on; 0 none. In what was the record's
                                  * padding byte: its size stays, 0.4.1 reads it */
#if BOARD_SMK37
    uint8_t snd_start[2], snd_held[2];   /* PATCH tap / hold sound: engine + 1 (0: default), preset / 0x7F / 0x80|slot */
#endif
} cf_set_t;
#if BOARD_SMK37
/* the hands' own volumes, apart from the rows' (level_chord, bass_level). They are kept where the FM-1 has the bass's
 * octave and its switch, which this unit does not offer (always 0, always on): 0x80 | 0..125 and 0x80 | 0..127. An older
 * version reads 0 and on. Without the bit: where the rows start, 96 and 88 */
#define CS_BASS_OCT 0
static uint32_t cs_live(const cf_set_t *s, uint32_t bass)
{
    uint8_t v = bass ? s->bass_on : (uint8_t)s->bass_oct;
    return v & 0x80u ? v & 0x7Fu : bass ? 88u : 96u;
}
static void cs_live_set(cf_set_t *s, uint32_t bass, uint32_t v)
{
    if (bass)
        s->bass_on = (uint8_t)(0x80u | v);
    else
        s->bass_oct = (int8_t)(0x80u | (v > 125u ? 125u : v));
}
#else
#define CS_BASS_OCT cs.bass_oct
#endif
#define CF_RESUME_ON 0x80u
#define CF_RESUME_SONG 0x40u
#define CF_SET_MARK05 0xC5u    /* cs.mark: the record is 0.5's or later (out of 0.4.x's QUANT range, 0..2) */
#define CF_INCH_ALL 1u         /* cs.in_ch: every channel; 2..17 channels 1..16 */

#define CF_EXPR_TAG 0xA0u
#define CF_EXPR_VEL 1u
#define CF_EXPR_AT 2u
#if BOARD_SMK37
#define CF_EXPR_DEFAULT (CF_EXPR_TAG | (3u << 2) | CF_EXPR_VEL)   /* (two contacts a key: velocity works at once) */
#else
#define CF_EXPR_DEFAULT (CF_EXPR_TAG | (3u << 2))
#endif
#define CF_EXPR_MIX_TAG 0x80u
#define CF_AT_LEVELS_FULL (128u + 124u)
static uint8_t cf_at_level(uint8_t packed, int effect)
{
    static const uint8_t place[] = {1, 5, 25};
    return ((packed & 127u) / place[effect]) % 5u;
}
static cf_set_t cs;

static void cs_defaults(cf_set_t *s)
{
    cf_chord_defaults(&s->chord);
    s->glide_ms = 0;
    s->glide_always = 0;              /* Legato: a glide between held chords only */
    s->vel = 100;
    s->expression = CF_EXPR_DEFAULT;
    s->at_levels = CF_AT_LEVELS_FULL;
    s->bass_on = 1;
    s->octaver = 0;
    s->bass_oct = 0;
    s->bass_level = 96;
    s->metro_level = 0;
    s->beats = 4;
    s->bpm = 100;
    s->accent = 3;                   /* Lime */
    s->env_link = 1;
    s->midi_out = 1;
    s->ch_chord = 0;
    s->ch_bass = 1;
    s->lights = 2;
    s->click = 0;
    s->backdrop = FL_BD_SCENE;
    s->fx = CFX_DEFAULT;
    s->snd[0] = s->snd[1] = 0;
    s->retrig = CF_RT_WAIT;
    {
        static const cf_arp_t A = CF_ARP_DEFAULT;
        s->arp = A;
    }
    s->notes_in = CF_NI_KEYS;
    s->arp_keep = 0;
    s->mark = CF_SET_MARK05;
    s->in_ch = CF_INCH_ALL;                      /* (nothing goes quiet after an update: every channel, as 0.5) */
    s->boot_sound = 1;
    s->level_chord = s->level_layer = 104;       /* (params.c P_LEVEL's own) */
    s->level_drums = 104;
    s->snd_layer = 0xFFFFu;
    s->ch_layer = 2;                             /* (channel 3) */
    s->ch_drums = 9;                             /* (channel 10: General MIDI's drums) */
    s->seq_hint = 0;
    s->resume = 0;
#if BOARD_SMK37
    s->snd_start[0] = s->snd_start[1] = 0;
    s->snd_held[0] = s->snd_held[1] = 0;
#endif
}

/* --------------------------------------------------------- the UI's own --- */
typedef struct {
    uint8_t scr;                 /* the screen */
    uint8_t page[SCR_N];         /* each screen's page (SELECT / PRESETS) */
    uint8_t sel_btn;             /* SEL: the chord button being edited */
    uint8_t edit_sec;            /* EDIT: the section (OP1..OP6, PIT, GLO) */
    uint8_t edit_part;           /* EDIT: the sound edited, 0 chord 1 bass */
    uint8_t env_tgt;             /* ENV: 0 chord + bass, 1 chord, 2 bass, 3 the sequencer's LAYER */
    uint8_t fx_pos;              /* FX: the selected place in the chain */
    uint8_t arp_on;              /* the arpeggiator plays (K1 on the ARP page; since 0.5 as it was at the power-off:
                                  * cs.arp_keep) */
    uint8_t save_new;            /* SAVE: as a new sound (else over itself) */
    char save_name[13];          /* .. its name, being edited */
    uint8_t save_cur;            /* .. the letter K3 changes */
    uint32_t save_hold;          /* .. when SAVE went down on the SAVE screen (0: not held) */
    uint32_t rec_hold;           /* when REC went down (0: up): a tap or a hold (cf_rec_poll) */
    uint8_t rec_fired;           /* .. the hold acted: its release does nothing */
    uint8_t save_del;            /* .. ACTION Delete (a user sound only) */
    uint32_t now, last_ms;       /* ms */
    uint32_t frame_dt;           /* ms since the frame before */
    uint32_t keys;               /* the note keys down: the FM-1's own (pkeys) and an outside keyboard's (xkeys) */
    uint32_t pkeys, xkeys;       /* .. as last read; .. held from outside (NOTES IN FM-1 keys: cf_ui.c cf_xq_drain) */
    uint8_t xcnt[27];            /* .. outside notes down on each key (two octaves of one key fold onto it) */
    uint8_t xnote[128];          /* each outside note down: 0 up, key + 1, or 0xFF a root (NOTES IN Roots) */
    uint8_t xroots;              /* .. roots down from outside */
    uint32_t knob_ms[4];         /* when each knob last moved (its cell lights) */
    uint8_t knob_last;
    /* popups over the plant */
    uint8_t pop;                 /* POP_* */
    uint32_t pop_until;
    char msg[64];                /* (two lines at most, a '\n' between them) */
    uint8_t booted;
    uint32_t frames;
    uint32_t idle_ms;            /* since the last touch */
    uint8_t upd_left, upd_stub;  /* the update gesture's countdown (cf_shim.c cr_update_poll) */
    uint8_t edited[3];           /* a part's sound changed since it was loaded (SAVE keeps it): chord, bass, layer */
} cf_ui_t;
enum { POP_NONE, POP_SOUND_CHORD, POP_SOUND_BASS, POP_ALGO, POP_OCTAVE, POP_MSG, POP_SOUND_LAYER };
static cf_ui_t cu;
#if BOARD_SMK37
#define CFK_GUEST 0xFFu                          /* cfk_own[0]: the guest sound (PATCH held, cf_smk.c) */
static struct {
    uint8_t on, away, kept, edited, own, back, e, was_e;
    uint16_t pos, was_pos;
} cu_guest;
#endif

#if !BOARD_SMK37
/* the plant */
#define FLW 120
#define FLH 70
static uint8_t fl_px[FLW * FLH] __attribute__((section(".pool")));
static flora_t flo __attribute__((section(".pool")));
static flc_t fl_cv = {fl_px, FLW, FLH};
#else                                            /* (no plant on the SMK-37: its menus are plain, colour tells something) */
#define flora_render(f, c) ((void)0)
#define fb_veil(x, y, w, h, c) ((void)0)
#endif

/* ---------------------------------------------------------- colours --- */
/* palette entries 48..55: the interface colour's ramp, twice (C_ACC and C_SEC: the drawing still tells the two roles
 * apart, they share the one colour) */
#define C_ACC(s) ((uint8_t)(48 + (s)))
#define C_SEC(s) ((uint8_t)(52 + (s)))
static uint32_t cf_pal[64];

#ifndef CF_EMU
/* The FM-1's panel lifts the dark tones and washes out soft colours: the palette, made on a monitor, came out pale and
 * grey there (the owner's photos, 2026-10-15). On the device every colour is recalculated once, here: its saturation
 * raised away from its own luma, then a gamma of 1.2 (darks a little deeper, white and black kept). The interface's
 * neutrals (entries 0..7: background, panels, text) get x1.6. The colours (the plant's ramps, the accent, the sky) get
 * more the softer they are: x2.5 for a pastel down to x1.5 for a full colour, by the square of the colour's own
 * saturation, so the pale pinks rise to where the aqua already was. The emulator shows the palette as designed.
 * CF_PANEL_PLAIN builds the device without it. (rc6 flat x1.4: "much better"; rc8 flat x1.6: "super", but the blue
 * flower far stronger than the rest; the owner: raise the others.) */
static const uint8_t CF_PANEL_GAMMA[256] = {
      0,   0,   1,   1,   2,   2,   3,   3,   4,   5,   5,   6,   7,   7,   8,   9,
      9,  10,  11,  11,  12,  13,  13,  14,  15,  16,  16,  17,  18,  19,  20,  20,
     21,  22,  23,  24,  24,  25,  26,  27,  28,  28,  29,  30,  31,  32,  33,  34,
     34,  35,  36,  37,  38,  39,  40,  40,  41,  42,  43,  44,  45,  46,  47,  48,
     49,  49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  62,
     63,  64,  65,  66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,  78,
     79,  80,  81,  82,  83,  84,  85,  86,  87,  88,  89,  90,  91,  92,  93,  94,
     95,  96,  97,  98,  99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110,
    112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
    128, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 144, 145,
    146, 147, 148, 149, 150, 151, 152, 153, 155, 156, 157, 158, 159, 160, 161, 162,
    163, 165, 166, 167, 168, 169, 170, 171, 172, 173, 175, 176, 177, 178, 179, 180,
    181, 183, 184, 185, 186, 187, 188, 189, 191, 192, 193, 194, 195, 196, 197, 199,
    200, 201, 202, 203, 204, 205, 207, 208, 209, 210, 211, 212, 214, 215, 216, 217,
    218, 219, 221, 222, 223, 224, 225, 226, 228, 229, 230, 231, 232, 234, 235, 236,
    237, 238, 239, 241, 242, 243, 244, 245, 247, 248, 249, 250, 251, 253, 254, 255,
};
static uint32_t cf_panel_fix(uint32_t c, int colour)
{
    int32_t ch[3] = {(int32_t)((c >> 16) & 255u), (int32_t)((c >> 8) & 255u), (int32_t)(c & 255u)};
    int32_t y = (ch[0] * 77 + ch[1] * 150 + ch[2] * 29) >> 8, i, v, mx, mn, sat, k;
    uint32_t out = 0;
    mx = ch[0] > ch[1] ? ch[0] : ch[1];
    mx = mx > ch[2] ? mx : ch[2];
    mn = ch[0] < ch[1] ? ch[0] : ch[1];
    mn = mn < ch[2] ? mn : ch[2];
    sat = mx ? (mx - mn) * 256 / mx : 0;          /* the colour's own saturation, 0..256 */
    k = colour ? 637 - ((258 * ((sat * sat) >> 8)) >> 8) : 410;   /* in 1/256: x2.49 .. x1.48; the neutrals x1.6 */
    for (i = 0; i < 3; i++) {
        v = y + (((ch[i] - y) * k) >> 8);
        v = v < 0 ? 0 : v > 255 ? 255 : v;
        out = (out << 8) | CF_PANEL_GAMMA[v];
    }
    return out;
}
#endif

#if BOARD_SMK37
/* the SMK-37's colours. One table (cf_smkcol.h, made by tools/smk37/make_colors.py) for the screen and for the pads'
 * lights, in several sets (GLOBE > Pads > COLORS). A thing has one colour everywhere: a kind of chord, a drum, a row of the
 * sequencer, an effect.
 *   SMK_FC(f) a kind of chord (SMF_*, cf_smkn.c, from 1) as its background on the main screen, SMK_FL(f) the same light
 *   enough for the dark screen; SMK_DC(p) a drum (p: its place on the pads), SMK_DD(p) its dark shade; SMK_ROW(r, s) a row
 *   (SQ_CHORDS .. SQ_DRUMS): 0 full, 1 letters in it on the dark, 2 the dark band, 3 between; SMK_FXC(e) an effect
 * C_ACC and cf_panel are the colour of what is on the screen, smk_accent: a page's title, its knobs, its frames */
#include "cf_smkcol.h"
#define SMK_FC(f) ((uint8_t)(85 + (f)))
#define SMK_FL(f) ((uint8_t)(111 + (f)))
#define SMK_DC(p) ((uint8_t)(96 + (p)))
#define SMK_DD(p) ((uint8_t)(104 + (p)))
#define SMK_JB(k, s) ((uint8_t)(128 + (k) * 4 + (s)))   /* EDIT knob k: 0 letters, 1 bar, 2 cell, 3 turned */
#define SMK_JS(j, s) ((uint8_t)(144 + (j) * 2 + (s)))   /* EDIT pad job j: 0 bright, 1 dark */
#define SMK_ROW(r, s) FL_C(FL_R_JADE + (r), s)
#define SMK_KEYC 122u                            /* a piano key that is up, white, black */
#define SMK_KEYB 123u
enum { JOB_NONE, JOB_LOUD, JOB_TIME, JOB_PITCH, JOB_TONE, JOB_MOVE, JOB_N };
#define SMK_JOB_TURN 85                          /* (how far a job turns the page's hue at most: 20 degrees of 1536 steps) */
static const uint8_t SMK_JOB_DC[JOB_N] = {0, 1, 3, 2, 0, 5};   /* drum colours: yel, turq, pink, red, grn */
#define SMK_KEYT(c, b) ((uint8_t)(160u + (c) * 2u + (b)))   /* scale key tints (160..167; 128..159 left free) */
#define SMK_SNDB(k, s) ((uint8_t)(171u + (k) * 3u + (s)))   /* the list of sounds, by kind: 0 1 a row's band, 2 the middle's */
#define SMK_KEYG 180u                            /* a key with a finger on it */
#define SMK_KEYX(b) ((uint8_t)(181u + (uint32_t)(b)))   /* a key that is not in the scale, white, black */
#define SMK_SNDC(k) ((uint8_t)(168u + (k)))      /* top bar sound name by kind (168..170) */
static const uint8_t SMK_KIND_DC[3] = {3, 1, 2}; /* FM, analog, recorded: each its drum colour */
static const uint8_t SMK_FX_AT[6] = {3, 4, 6, 0, 5, 2};   /* (CFX_*: the filter as the hat, the reverb as the open hat, ..) */
#define SMK_FXC(e) SMK_DC(SMK_FX_AT[(e) % 6u])
static const smk_col_t *smk_pal = &SMK_COL[0];
/* the scale's colours on the keys (GLOBE > Chords, keys > KEYS): 0 Colors, 1 Soft, 2 Plain; between PRESSURE and the set of colours */
#define smk_key_col() ((cs.backdrop >> 2) & 3u)
#define smk_col_at() ((cs.backdrop >> 4) & 7u)   /* (kept with PRESSURE: cf_ui.c SMK_PRESS) */
#define smk_staff_off() (cs.backdrop >> 7)       /* GLOBE > Pads, colors > STAFF: the notes written beside the name (cf_smkw.c) */
/* the chord pads' kinds: DIM MIN MAJ SUS, 6 m7 M7 9 (SMF_*, as each sounds alone) */
static const uint8_t SMK_PAD_FIELD[8] = {4, 2, 1, 3, 8, 5, 6, 10};
static uint8_t cf_intro_on = 1;                  /* (cf_splash.c) */
static uint32_t cf_intro_t;
static uint16_t smk_565(uint32_t r, uint32_t g, uint32_t b)   /* (byte-swapped, as fb_lut has it) */
{
    uint32_t v = r >> 3 << 11 | g >> 2 << 5 | b >> 3;
    return (uint16_t)(v >> 8 | (v & 0xFFu) << 8);
}
static void smk_mix(uint8_t *o, const uint8_t *a, const uint8_t *b, uint32_t k)   /* a, k / 256 of b in it */
{
    uint32_t i;
    for (i = 0; i < 3u; i++)
        o[i] = (uint8_t)((a[i] * (256u - k) + b[i] * k) >> 8);
}
static int smk_lut(uint32_t i, const uint8_t *c)
{
    uint16_t s = smk_565(c[0], c[1], c[2]);
    if (fb_lut[i] == s)
        return 0;
    fb_lut[i] = s;
    return 1;
}
static void smk_retile(uint32_t lo, uint32_t n)  /* resend the tiles that show a colour of lo .. lo + n - 1. (A fixed
                                                  * mark: a tile marked twice in one frame stays marked) */
{
    uint32_t i, k;
    for (i = 0; i < FB_TX * FB_TY; i++) {
        const uint8_t *p = fb + i / FB_TX * FB_TS * FB_W + i % FB_TX * FB_TS;
        for (k = 0; k < FB_TS * FB_TS; k++)
            if (p[k / FB_TS * FB_W + k % FB_TS] - lo < n) {
                fb_hash[i] = 0u;
                break;
            }
    }
}
static int32_t smk_hue(const uint8_t *c)         /* 0 .. 1535, red 0, green 512, blue 1024 */
{
    int32_t a = c[0], g = c[1], b = c[2], hi = a > g ? a : g, lo = a < g ? a : g, d;
    hi = hi > b ? hi : b;
    lo = lo < b ? lo : b;
    d = hi - lo;
    if (!d)
        return 0;
    return (hi == a ? (g - b) * 256 / d + 1536 : hi == g ? (b - a) * 256 / d + 512 : (a - g) * 256 / d + 1024) % 1536;
}
/* c with its hue turned a sixth of the way toward that of t, SMK_JOB_TURN at most: as bright and as full as it was */
static void smk_turn(uint8_t *o, const uint8_t *c, const uint8_t *t)
{
    int32_t h = smk_hue(c), d = (smk_hue(t) - h + 1536 + 768) % 1536 - 768, hi, lo, i;
    d /= 6;
    d = d > SMK_JOB_TURN ? SMK_JOB_TURN : d < -SMK_JOB_TURN ? -SMK_JOB_TURN : d;
    h = (h + d + 1536) % 1536;
    hi = c[0] > c[1] ? c[0] : c[1];
    hi = hi > c[2] ? hi : c[2];
    lo = c[0] < c[1] ? c[0] : c[1];
    lo = lo < c[2] ? lo : c[2];
    for (i = 0; i < 3; i++) {                    /* (how far this channel's own place is, 0 .. 768) */
        int32_t w = h - i * 512;
        w = w < 0 ? -w : w;
        w = w > 768 ? 1536 - w : w;
        w = w <= 256 ? 256 : w >= 512 ? 0 : 512 - w;
        o[i] = (uint8_t)(lo + (hi - lo) * w / 256);
    }
}
static void smk_lift(uint8_t *o, const uint8_t *c)   /* a dark colour: the same hue light enough for the dark screen */
{
    uint32_t top = c[0] > c[1] ? c[0] : c[1], i;
    top = top > c[2] ? top : c[2];
    for (i = 0; i < 3u; i++)
        o[i] = (uint8_t)(top < 170u ? c[i] * 190u / top + 22u : c[i]);
}
static const uint8_t SMK_K0[3] = {0, 0, 0}, SMK_K1[3] = {250, 246, 236};
/* the colour that the screen's own parts take. Only the tiles that show it are sent again */
static void smk_accent(const uint8_t *c)
{
    static const uint8_t G[4] = {12, 22, 34, 58}, P[4] = {8, 26, 52, 84}, A[4] = {0, 0, 110, 170};
    static uint32_t last = 1;
    uint32_t v = (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2], i;
    uint8_t o[3], g[3];
    if (v == last)
        return;
    last = v;
    for (i = 0; i < 4u; i++) {
        smk_mix(o, c, i ? SMK_K0 : SMK_K1, i ? A[i] : 70u);
        smk_lut(48u + i, o);
        smk_lut(52u + i, o);
        g[0] = g[1] = g[2] = G[i];
        smk_mix(o, g, c, P[i]);
        smk_lut(56u + i, o);
    }
    smk_retile(48u, 12u);
}
static void smk_palette(void)                    /* after cf_palette_build's own */
{
    static const uint8_t N[7][3] = {{0, 0, 0}, {22, 22, 22}, {36, 35, 34}, {70, 68, 65}, {246, 241, 230}, {204, 198, 184}, {152, 146, 134}};
    static const uint8_t KEY[2][3] = {{112, 108, 100}, {38, 37, 35}}, B[4] = {0, 64, 190, 120};
    static const uint8_t SK[3] = {0, 1, 3};      /* major, minor, other (dim/aug/..) */
    uint32_t i, k;
    uint8_t o[3], l[3];
    smk_pal = &SMK_COL[smk_col_at() % SMK_NCOL];
    for (i = 0; i < 7u; i++)
        smk_lut(i, N[i]);
    for (i = 0; i < 2u; i++)
        smk_lut(SMK_KEYC + i, KEY[i]);
    for (i = 0; i < 10u; i++) {
        smk_lut(SMK_FC(i + 1u), smk_pal->kind[i]);
        smk_lift(o, smk_pal->kind[i]);
        smk_lut(SMK_FL(i + 1u), o);
    }
    for (i = 0; i < 8u; i++) {
        smk_lut(SMK_DC(i), smk_pal->drum[i]);
        smk_mix(o, smk_pal->drum[i], SMK_K0, 180u);
        smk_lut(SMK_DD(i), o);
    }
    for (i = 0; i < 4u; i++)                     /* chords as a major one, bass blue, layer green, drums pink */
        for (k = 0; k < 4u; k++) {
            smk_mix(o, i ? smk_pal->drum[i == 1u ? 4 : i == 2u ? 5 : 2] : smk_pal->kind[0], k == 1u ? SMK_K1 : SMK_K0, B[k]);
            smk_lut(SMK_ROW(i, k), o);
        }
    for (i = 0; i < 3u; i++) {                   /* scale keys: lifted triad kind mixed into white/black key */
        smk_lift(l, smk_pal->kind[SK[i]]);
        for (k = 0; k < 2u; k++) {
            smk_mix(o, KEY[k], l, (k ? 120u : 110u) >> (smk_key_col() == 1u));
            smk_lut(SMK_KEYT(i, k), o);
        }
    }
    {
        static const uint8_t OUT[2][3] = {{46, 44, 41}, {24, 23, 22}}, G[3] = {150, 224, 60};   /* (none of the five sets has it on a key) */
        smk_lut(SMK_KEYG, G);
        for (k = 0; k < 2u; k++)
            smk_lut(SMK_KEYX(k), OUT[k]);
    }
    for (k = 0; k < 2u; k++) {                   /* in the scale, no such chord: neutral tint toward SMK_K1 */
        smk_mix(o, KEY[k], SMK_K1, 76u);
        smk_lut(SMK_KEYT(3u, k), o);
    }
    for (i = 0; i < 3u; i++) {                   /* top bar sound name: FL_INK mixed with lifted kind colour */
        smk_lift(l, smk_pal->drum[SMK_KIND_DC[i]]);
        smk_mix(o, N[4], l, 130u);
        smk_lut(SMK_SNDC(i), o);
        for (k = 0; k < 3u; k++) {               /* .. and the bands of the list: every other row a little lighter */
            static const uint8_t G[3] = {10, 20, 34}, P[3] = {14, 30, 52};
            uint8_t g[3] = {G[k], G[k], G[k]};
            smk_mix(o, g, l, P[k]);
            smk_lut(SMK_SNDB(i, k), o);
        }
    }
    fb_full = 1;
}
#endif

static void cf_palette_build(void)
{
    uint32_t i;
    for (i = 0; i < FL_PAL_SIZE; i++)
        cf_pal[i] = fl_pal_rgb[i];
    for (i = 0; i < 4u; i++) {
        const cf_theme_t *th = &CF_THEMES[cs.accent % CF_NTHEMES];
        cf_pal[48 + i] = !i && th->light ? th->light : fl_pal_rgb[FL_C(th->ramp, i)];
        cf_pal[52 + i] = cf_pal[48 + i];
    }
    for (i = 0; i < 8u; i++)
        cf_pal[56 + i] = fl_back_rgb[i];
#if !defined CF_EMU && !defined CF_PANEL_PLAIN
    for (i = 0; i < 64u; i++)
        cf_pal[i] = cf_panel_fix(cf_pal[i], i >= FL_RAMP0);
#endif
    fb_palette(cf_pal, 64);
#if BOARD_SMK37
    smk_palette();
#endif
}
