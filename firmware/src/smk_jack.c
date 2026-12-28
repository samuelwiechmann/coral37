/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Coral37 contributors */
/* The 3.5 mm socket: MIDI out (hal/smk_uart_tx.h, from Skiff by way of ChoralRoot). It does not need USB, and USB's
 * settings do not touch it. GLOBE > MIDI > CABLE says what goes out:
 *
 *   smk_jack 1 (the first setting)  the clock: 24 pulses a beat at the tempo, always, so another instrument has the
 *                                   tempo before anything plays; a start when the beat starts (a rhythm, a pattern, the
 *                                   round), a stop when it ends
 *            2                      .. and the notes, on the channels of GLOBE > Channels
 *            0                      nothing
 * The panel's own messages (cf_smkp.c, channels 13 to 16) never go here: they would fill the cable, which carries about
 * 2500 bytes a second. Included by usb.c after smk_tx.c; the clock itself: cf_out.c smk_jack_clock. */
static volatile uint8_t smk_jack = 1;
#include "../hal/smk_uart_tx.h"
static void smk_jack_off(void)                   /* every channel's notes end */
{
    uint32_t c;
    for (c = 0; c < 16u; c++)
        smk_uart_tx_pkt(0x0Bu | (0xB0u | c) << 8 | 123u << 16);
}
