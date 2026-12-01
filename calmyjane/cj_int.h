/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave internals shared by the Calmy Jane overlay sources.
 *
 * The overlay is linked on its own (tools/calmyjane/Build-Overlay.ps1) and
 * reaches stock-image services only through the cj_host table it is handed;
 * the macros below route the familiar SDK calls there. */
#ifndef CJ_INT_H
#define CJ_INT_H
#include "cj_host.h"

extern const struct cj_host *cj_host;
#define fm1_millis() (cj_host->millis())
#define fm1_led_set(key, on) (cj_host->led_set((key), (on)))
#define fm1_screen_submit(x, y, w, h, p, n) (cj_host->screen_submit((x), (y), (w), (h), (p), (n)))
#define fm1_screen_pending() (cj_host->screen_pending())
#define fm1_engine_pause() (cj_host->engine_pause())
#define fm1_engine_resume() (cj_host->engine_resume())
#define fm1_engine_stop() (cj_host->engine_stop())
#define groove_master_update(adc) (cj_host->master_update(adc))

/* Overlay entry points (see cj_overlay.c). */
int cj_panel(const struct fm1_controls *controls);
FM1_AUDIO_CODE void cj_render(int32_t *output);
int cj_midi(const uint8_t *message, size_t bytes);
FM1_AUDIO_CODE unsigned cj_audio_active(void);
/* Greeting sample: 16 kHz mu-law, provided by the overlay loader. */
void cj_hello_set(const uint8_t *ulaw, unsigned samples);

enum {
    CJ_ENGINES = 4,
    CJ_EDIT_PAGES = 3,          /* EDIT button cycles through these */
    CJ_PAGE_PARAMS = 4,         /* one parameter per KNOB 1-4 */
    CJ_PARAM_ENV = CJ_EDIT_PAGES * CJ_PAGE_PARAMS,  /* 12..15: ENV page */
    CJ_PARAM_MOD = CJ_PARAM_ENV + CJ_PAGE_PARAMS,   /* 16..19: LFO page */
    CJ_PARAMS = CJ_PARAM_MOD + CJ_PAGE_PARAMS,      /* 20 per engine */
    CJ_FX_PARAMS = 4,
    CJ_STEPS = 32,
    CJ_PATTERNS = 8,
    CJ_SCALES = 8
};
enum { CJ_ACID, CJ_NEON, CJ_FOLD, CJ_STRING };

/* Parameter display kinds. Values are always 0..max knob positions. */
enum { CJ_NUM, CJ_BIPOLAR, CJ_LIST, CJ_OFF_NUM };
struct cj_param {
    const char *name;
    uint8_t max, def, kind;
    const char *const *names; /* CJ_LIST only */
};
struct cj_engine_desc {
    const char *name, *tagline, *about;
    uint16_t color;
    uint8_t edit_pages;          /* 2 or 3 */
    uint8_t root;                /* MIDI note of sequencer note 0 */
    int8_t key_octave;           /* default keyboard octave shift */
    uint8_t poly;
    const char *page_title[CJ_EDIT_PAGES + 2]; /* EDIT pages, ENV, LFO */
    struct cj_param param[CJ_PARAMS];
};
extern const struct cj_engine_desc cj_engines[CJ_ENGINES];
extern const struct cj_param cj_fx_param[CJ_FX_PARAMS];
extern const char *const cj_scale_names[CJ_SCALES];

/* Step flags. A step without CJ_GATE is a rest. */
enum { CJ_GATE = 1, CJ_ACCENT = 2, CJ_SLIDE = 4, CJ_TIE = 8 };
struct cj_step { int8_t note; uint8_t flags; };
struct cj_pattern { struct cj_step step[CJ_STEPS]; uint8_t length; };

struct cj_state {
    uint8_t engine;
    uint8_t param[CJ_ENGINES][CJ_PARAMS];
    uint8_t fx[CJ_FX_PARAMS];
    uint16_t tempo;            /* BPM 40..240 */
    uint8_t swing;             /* 0..50 (%, 0 = straight, 50 = hard shuffle) */
    uint8_t gate;              /* 10..100 % of a step */
    int8_t root_shift;         /* -12..+12 semitones on top of engine root */
    uint8_t pattern, next_pattern;
    uint8_t gen_density, gen_accent, gen_slide, gen_scale, gen_range;
    struct cj_pattern pat[CJ_PATTERNS];
    /* live state shared with audio */
    volatile uint8_t playing, keys_transpose;
    volatile int8_t transpose;
    volatile uint8_t play_step;
    volatile uint8_t greeting;  /* greeting sample is playing */
};
extern struct cj_state cj;

/* Control -> audio events. */
enum { CJ_EV_NOTE_ON = 1, CJ_EV_NOTE_OFF, CJ_EV_ALL_OFF, CJ_EV_START, CJ_EV_STOP,
       CJ_EV_ENGINE, CJ_EV_HELLO, CJ_EV_INTRO };
int cj_event(uint8_t type, uint8_t a, uint8_t b);       /* panel task */
int cj_event_midi(uint8_t type, uint8_t a, uint8_t b);  /* MIDI routing task */

void cj_dsp_init(void);
void cj_state_defaults(void);
void cj_set_audio_active(unsigned on);
/* Copy the most recent output for the oscilloscope: count values -128..127. */
void cj_scope_read(int8_t *out, unsigned count);
/* Sequencer playhead as 0..255 fraction of the current step. */
unsigned cj_step_phase(void);
unsigned cj_output_peak(void);

/* Sequencer pattern tools (control task). */
void cj_pattern_generate(struct cj_pattern *p, unsigned engine);
void cj_pattern_mutate(struct cj_pattern *p);
void cj_pattern_shift(struct cj_pattern *p, int delta);
void cj_pattern_clear(struct cj_pattern *p);
void cj_pattern_demo(struct cj_pattern *p);
uint32_t cj_random(void);

#endif
