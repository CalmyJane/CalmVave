/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave: the hidden "Calmy Jane" synth mode for the M-VAVE FM-1.
 *
 * The stock instrument stays untouched by default. Holding OCT- and OCT+
 * together for one second switches the whole panel and the audio path over to
 * this mode (greeting sample, synth menu, own engines and sequencer). The same
 * gesture returns to the stock instrument. */
#ifndef CJ_H
#define CJ_H
#include <stddef.h>
#include <stdint.h>
#include "fm1.h"

struct fm1_controls;

/* Audio ISR: nonzero while Calmy Jane mode owns the audio path. */
FM1_AUDIO_CODE unsigned cj_audio_active(void);
/* Audio ISR: render one FM1_BLOCK_FRAMES stereo block of signed Q23. */
FM1_AUDIO_CODE void cj_render(int32_t *output);

/* Control task, called by the stock panel loop right after reading controls.
 * Returns CJ_STOCK to let the stock panel continue, CJ_OWNED when this mode
 * consumed the tick, or CJ_RETURNED on the tick that hands the panel back
 * (the stock screen must repaint everything). */
enum { CJ_STOCK = 0, CJ_OWNED = 1, CJ_RETURNED = 2 };
int cj_panel_hook(const struct fm1_controls *controls);

/* MIDI routing task: returns nonzero when the message was consumed. */
int cj_midi_hook(const uint8_t *message, size_t bytes);

#endif
