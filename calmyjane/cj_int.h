/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave internals shared by the Calmy Jane overlay sources: an 8-track
 * techno groovebox (six synthesized drum voices, an acid bass and a synth
 * track), presets with four performance macros, and a groove generator.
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
/* Greeting sample: 16 kHz IMA ADPCM, provided by the overlay loader. */
void cj_hello_set(const uint8_t *adpcm, unsigned samples);

enum {
    CJ_ENGINES = 2,
    CJ_EDIT_PAGES = 3,
    CJ_PAGE_PARAMS = 4,
    CJ_PARAM_ENV = CJ_EDIT_PAGES * CJ_PAGE_PARAMS,  /* 12..15 */
    CJ_PARAM_MOD = CJ_PARAM_ENV + CJ_PAGE_PARAMS,   /* 16..19 */
    CJ_PARAMS = CJ_PARAM_MOD + CJ_PAGE_PARAMS,      /* 20 per engine */
    CJ_FX_PARAMS = 4,
    CJ_TRACKS = 8,
    CJ_DRUMS = 6,
    CJ_DRUM_PARAMS = 4,
    CJ_STEPS = 16,
    CJ_PATTERNS = 8,
    CJ_PRESETS = 8,
    CJ_MACROS = 4,
    CJ_SCALES = 8
};
enum { CJ_ACID, CJ_NEON };
/* T_ACID is the BASS track, T_SYNTH the single LEAD. */
enum { T_KICK, T_CLAP, T_HAT, T_OHAT, T_PERC, T_RMBL, T_ACID, T_SYNTH };

/* Performance macros a preset can put on KNOB 1-4. */
enum {
    M_FILTER,   /* DJ filter: left low-pass, right high-pass */
    M_BUILD,    /* one-knob drop builder: high-pass, snare roll, riser, then
                   silence at the top - let go for the drop */
    M_ROLL,     /* snare roll: 1/8, 1/16, 1/32, 1/48 with rising pitch */
    M_CRUSH,    /* bit + rate crusher */
    M_THROW,    /* delay throw: more send and feedback */
    M_SQUELCH,  /* bass: cutoff, resonance, env mod and distortion */
    M_DENSITY,  /* thin out or fill up hats and percussion */
    M_DRIVE,    /* master and kick distortion */
    M_KILL,     /* kick, rumble and bass kill for breakdowns */
    M_RUMBLE,   /* more, longer, dirtier rumble */
    M_GATE,     /* 16th trance gate on the lead */
    M_DECAY,    /* longer or shorter drums */
    M_KICK,     /* kick pitch and punch */
    M_SWING,
    M_COUNT
};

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
    uint8_t edit_pages;
    uint8_t root;
    int8_t key_octave;
    uint8_t poly;
    const char *page_title[CJ_EDIT_PAGES + 2];
    struct cj_param param[CJ_PARAMS];
};
extern const struct cj_engine_desc cj_engines[CJ_ENGINES];
extern const struct cj_param cj_fx_param[CJ_FX_PARAMS];
extern const struct cj_param cj_drum_param[CJ_DRUM_PARAMS];
extern const char *const cj_scale_names[CJ_SCALES];
extern const char *const cj_macro_names[M_COUNT];
extern const char *const cj_track_names[CJ_TRACKS];
extern const uint16_t cj_track_colors[CJ_TRACKS];

/* Step flags. A step without CJ_GATE is a rest. */
enum { CJ_GATE = 1, CJ_ACCENT = 2, CJ_SLIDE = 4, CJ_RATCHET = 8 };
struct cj_step { int8_t note; uint8_t flags; };
struct cj_pattern {
    struct cj_step step[CJ_TRACKS][CJ_STEPS];
    uint8_t length[CJ_TRACKS];               /* 1..16: tracks may run polymetric */
};

struct cj_preset {
    const char *name, *about;
    uint8_t tempo, swing, engine, root, scale, chord;
    uint8_t style[8];        /* generator recipe, see cj_engines.c */
    uint8_t macro[CJ_MACROS];
    uint8_t drum[CJ_DRUMS][CJ_DRUM_PARAMS];
    uint8_t level[CJ_TRACKS], send[CJ_TRACKS];
    uint8_t fx[CJ_FX_PARAMS];
};
extern const struct cj_preset cj_presets[CJ_PRESETS];

struct cj_state {
    uint8_t preset, engine;  /* engine: the SYNTH track's engine */
    uint8_t param[CJ_ENGINES][CJ_PARAMS];
    uint8_t drum[CJ_DRUMS][CJ_DRUM_PARAMS];
    uint8_t level[CJ_TRACKS], send[CJ_TRACKS];
    uint8_t fx[CJ_FX_PARAMS];
    uint8_t macro_id[CJ_MACROS], macro[CJ_MACROS];
    uint16_t tempo;
    uint8_t swing, gate, root, scale, chord;
    uint8_t style[8];
    uint8_t mute;            /* bit per track */
    uint8_t evolve;
    uint8_t pattern, next_pattern;
    struct cj_pattern pat[CJ_PATTERNS];
    /* live state shared with audio */
    volatile uint8_t playing, play_step, fill;
    volatile uint32_t tick, bars;
    volatile uint8_t greeting;
    volatile uint8_t hits;   /* bit per track: triggered since the panel last looked */
};
extern struct cj_state cj;

/* Control -> audio events. */
enum { CJ_EV_NOTE_ON = 1, CJ_EV_NOTE_OFF, CJ_EV_ALL_OFF, CJ_EV_START, CJ_EV_STOP,
       CJ_EV_ENGINE, CJ_EV_HELLO, CJ_EV_DRUM };
int cj_event(uint8_t type, uint8_t a, uint8_t b);       /* panel task */
int cj_event_midi(uint8_t type, uint8_t a, uint8_t b);  /* MIDI routing task */

void cj_dsp_init(void);
void cj_state_defaults(void);
void cj_set_audio_active(unsigned on);
void cj_scope_read(int8_t *out, unsigned count);
unsigned cj_step_phase(void);

/* Presets and the groove generator (control task). */
void cj_preset_load(unsigned index);
void cj_generate(struct cj_pattern *p, int only_track);   /* -1: all tracks */
void cj_variation(struct cj_pattern *p, unsigned strength);
void cj_track_clear(struct cj_pattern *p, unsigned track);
uint32_t cj_random(void);
static inline unsigned cj_melodic(unsigned track) { return track >= T_ACID; }
static inline int cj_track_root(unsigned track)
{
    return (int)cj.root + (track == T_ACID ? -12 : track == T_SYNTH ? 12 : 0);
}

#endif
