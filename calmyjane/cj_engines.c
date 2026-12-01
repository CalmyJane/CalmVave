/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave: synth engine descriptions, defaults and pattern tools.
 * Everything here runs on the control task. */
#include "cj_int.h"
#define CJ_SMALL __attribute__((minsize))
#include <string.h>

static const char *const acid_waves[] = {"SAW", "S>Q", "MIX", "Q<S", "SQR"};
static const char *const drive_types[] = {"SOFT", "FUZZ", "FOLD", "BITE"};
static const char *const lfo_shapes[] = {"TRI", "SAW", "SQR", "S&H"};
static const char *const sync_rates[] = {"4BAR", "2BAR", "1BAR", "1/2", "1/4", "1/8", "1/16", "1/32"};
static const char *const wobble_targets[] = {"CUT", "RES", "PTCH", "VOL"};
static const char *const fold_ratios[] = {"0.5", "1", "1.5", "2", "3", "3.5", "4", "5", "7"};
static const char *const on_off[] = {"OFF", "ON"};
static const char *const octaves[] = {"-2", "-1", "0", "+1", "+2"};
static const char *const voice_counts[] = {"MONO", "2", "3", "4"};
static const char *const delay_times[] = {"1/32", "1/16", "1/16T", "1/8", "1/8D", "3/16", "1/4", "1/4D"};

/* Keep the same layout as the stock pages: three EDIT pages, ENV, then the
 * LFO button. Each engine redefines what the LFO button means. */
const struct cj_engine_desc cj_engines[CJ_ENGINES] = {
    [CJ_ACID] = {
        "ACID", "SQUELCH BASS", "MONO 303-STYLE BASS. 24DB LADDER, ACCENT, SLIDE",
        0xfd20, 3, 36, -1, 0,
        {"FILTER", "VOICE", "DIRT", "ENVELOPE", "WOBBLE"},
        {
            {"CUTOFF", 127, 30, CJ_NUM, 0}, {"RESO", 127, 92, CJ_NUM, 0},
            {"ENVMOD", 127, 70, CJ_NUM, 0}, {"DECAY", 127, 55, CJ_NUM, 0},
            {"WAVE", 4, 0, CJ_LIST, acid_waves}, {"TUNE", 24, 12, CJ_BIPOLAR, 0},
            {"SLIDE", 127, 50, CJ_NUM, 0}, {"ACCENT", 127, 85, CJ_NUM, 0},
            {"DRIVE", 127, 40, CJ_NUM, 0}, {"TYPE", 3, 0, CJ_LIST, drive_types},
            {"SUB", 127, 0, CJ_NUM, 0}, {"LEVEL", 127, 100, CJ_NUM, 0},
            {"A.DECAY", 127, 110, CJ_NUM, 0}, {"RELEASE", 127, 10, CJ_NUM, 0},
            {"ACC.DEC", 127, 40, CJ_NUM, 0}, {"KEYTRK", 127, 40, CJ_NUM, 0},
            {"RATE", 7, 4, CJ_LIST, sync_rates}, {"DEPTH", 127, 0, CJ_NUM, 0},
            {"SHAPE", 3, 0, CJ_LIST, lfo_shapes}, {"TARGET", 3, 0, CJ_LIST, wobble_targets},
        }},
    [CJ_NEON] = {
        "NEON", "SUPERSAW CLOUD", "4-VOICE POLY, 5 DETUNED SAWS PER VOICE, STEREO",
        0xf81f, 3, 48, 0, 1,
        {"OSC", "FILTER", "SPACE", "ENVELOPE", "MOTION"},
        {
            {"DETUNE", 127, 45, CJ_NUM, 0}, {"SPREAD", 127, 90, CJ_NUM, 0},
            {"SUB", 127, 20, CJ_NUM, 0}, {"OCTAVE", 4, 2, CJ_LIST, octaves},
            {"CUTOFF", 127, 85, CJ_NUM, 0}, {"RESO", 127, 30, CJ_NUM, 0},
            {"ENVAMT", 127, 40, CJ_NUM, 0}, {"KEYTRK", 127, 64, CJ_NUM, 0},
            {"GLIDE", 127, 0, CJ_NUM, 0}, {"VOICES", 3, 3, CJ_LIST, voice_counts},
            {"NOISE", 127, 0, CJ_NUM, 0}, {"LEVEL", 127, 90, CJ_NUM, 0},
            {"ATTACK", 127, 8, CJ_NUM, 0}, {"DECAY", 127, 60, CJ_NUM, 0},
            {"SUSTAIN", 127, 90, CJ_NUM, 0}, {"RELEASE", 127, 50, CJ_NUM, 0},
            {"RATE", 127, 40, CJ_NUM, 0}, {"VIBRATO", 127, 0, CJ_NUM, 0},
            {"FILTER", 127, 0, CJ_NUM, 0}, {"PULSE", 127, 0, CJ_NUM, 0},
        }},
    [CJ_FOLD] = {
        "FOLD", "WEST COAST BONGO", "4-VOICE FM + WAVEFOLDER INTO A LOW PASS GATE",
        0x07ff, 3, 48, 0, 1,
        {"FOLDER", "LPG", "MORE", "CONTOUR", "CHAOS"},
        {
            {"FOLD", 127, 40, CJ_NUM, 0}, {"SYMM", 127, 64, CJ_BIPOLAR, 0},
            {"RATIO", 8, 3, CJ_LIST, fold_ratios}, {"FM", 127, 20, CJ_NUM, 0},
            {"DECAY", 127, 50, CJ_NUM, 0}, {"COLOR", 127, 80, CJ_NUM, 0},
            {"RELEASE", 127, 30, CJ_NUM, 0}, {"OCTAVE", 4, 2, CJ_LIST, octaves},
            {"GLIDE", 127, 0, CJ_NUM, 0}, {"DRIFT", 127, 10, CJ_NUM, 0},
            {"NOISE", 127, 0, CJ_NUM, 0}, {"LEVEL", 127, 95, CJ_NUM, 0},
            {"ATTACK", 127, 0, CJ_NUM, 0}, {"F.DECAY", 127, 45, CJ_NUM, 0},
            {"F.ENV", 127, 70, CJ_NUM, 0}, {"LOOP", 1, 0, CJ_LIST, on_off},
            {"RATE", 127, 30, CJ_NUM, 0}, {"FOLD", 127, 0, CJ_NUM, 0},
            {"PITCH", 127, 0, CJ_NUM, 0}, {"RANDOM", 127, 0, CJ_NUM, 0},
        }},
    [CJ_STRING] = {
        "STRING", "PLUCKED + BOWED", "4-VOICE KARPLUS-STRONG STRINGS WITH A BOW",
        0x07e0, 2, 48, 0, 1,
        {"PLUCK", "TONE", "", "BOW", "VIBRATO"},
        {
            {"DECAY", 127, 90, CJ_NUM, 0}, {"BRIGHT", 127, 80, CJ_NUM, 0},
            {"PICK", 127, 30, CJ_NUM, 0}, {"BODY", 127, 40, CJ_NUM, 0},
            {"DAMP", 127, 50, CJ_NUM, 0}, {"OCTAVE", 4, 2, CJ_LIST, octaves},
            {"STEREO", 127, 50, CJ_NUM, 0}, {"LEVEL", 127, 100, CJ_NUM, 0},
            {"-", 0, 0, CJ_NUM, 0}, {"-", 0, 0, CJ_NUM, 0},
            {"-", 0, 0, CJ_NUM, 0}, {"-", 0, 0, CJ_NUM, 0},
            {"BOW", 127, 0, CJ_NUM, 0}, {"ATTACK", 127, 20, CJ_NUM, 0},
            {"RELEASE", 127, 30, CJ_NUM, 0}, {"COLOR", 127, 60, CJ_NUM, 0},
            {"RATE", 127, 50, CJ_NUM, 0}, {"DEPTH", 127, 0, CJ_NUM, 0},
            {"DELAY", 127, 40, CJ_NUM, 0}, {"TREMOLO", 127, 0, CJ_NUM, 0},
        }},
};

const struct cj_param cj_fx_param[CJ_FX_PARAMS] = {
    {"TIME", 7, 5, CJ_LIST, delay_times}, {"FDBK", 127, 50, CJ_NUM, 0},
    {"MIX", 127, 0, CJ_NUM, 0}, {"CRUSH", 127, 0, CJ_OFF_NUM, 0},
};

const char *const cj_scale_names[CJ_SCALES] = {
    "MINOR", "PHRYG", "DORIAN", "PENTA", "BLUES", "MAJOR", "HARM", "CHROM"};
static const uint8_t scale_steps[CJ_SCALES][12] = {
    {0, 2, 3, 5, 7, 8, 10, 255},  {0, 1, 3, 5, 7, 8, 10, 255}, {0, 2, 3, 5, 7, 9, 10, 255},
    {0, 3, 5, 7, 10, 255},        {0, 3, 5, 6, 7, 10, 255},    {0, 2, 4, 5, 7, 9, 11, 255},
    {0, 2, 3, 5, 7, 8, 11, 255},  {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};

struct cj_state cj;
static uint32_t seed = 0x2545f491U;

CJ_SMALL uint32_t cj_random(void)
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return seed;
}
CJ_SMALL static unsigned chance(unsigned percent) { return cj_random() % 100U < percent; }

CJ_SMALL void cj_pattern_clear(struct cj_pattern *p)
{
    memset(p->step, 0, sizeof p->step);
    if (!p->length) p->length = 16;
}

/* A classic squelchy 16-step line to greet with. */
CJ_SMALL void cj_pattern_demo(struct cj_pattern *p)
{
    static const int8_t notes[16] = {0, 0, 12, 0, 3, 0, 15, 5, 0, 12, 0, 10, 7, 0, 12, 3};
    static const uint8_t flags[16] = {
        CJ_GATE | CJ_ACCENT, CJ_GATE, CJ_GATE | CJ_SLIDE, CJ_GATE, CJ_GATE | CJ_ACCENT, 0,
        CJ_GATE | CJ_SLIDE, CJ_GATE, CJ_GATE | CJ_ACCENT, CJ_GATE | CJ_SLIDE, CJ_GATE, CJ_GATE,
        CJ_GATE | CJ_ACCENT, CJ_TIE | CJ_GATE, CJ_GATE | CJ_SLIDE, CJ_GATE | CJ_ACCENT};
    memset(p, 0, sizeof *p);
    p->length = 16;
    for (unsigned i = 0; i < 16; ++i) { p->step[i].note = notes[i]; p->step[i].flags = flags[i]; }
}

CJ_SMALL static int scale_note(unsigned scale, int degree)
{
    const uint8_t *s = scale_steps[scale % CJ_SCALES];
    unsigned count = 0;
    while (count < 12 && s[count] != 255) ++count;
    int octave = degree >= 0 ? degree / (int)count : -((-degree + (int)count - 1) / (int)count);
    int index = degree - octave * (int)count;
    return octave * 12 + s[index];
}

/* Acid line generator: root-heavy, scale-aware, with octave jumps, slides
 * and accents. Density/accent/slide/range come from the SEQ GEN page. */
CJ_SMALL void cj_pattern_generate(struct cj_pattern *p, unsigned engine)
{
    unsigned length = p->length ? p->length : 16;
    unsigned density = 35U + cj.gen_density * 60U / 127U;
    unsigned accents = cj.gen_accent * 60U / 127U;
    unsigned slides = cj.gen_slide * 50U / 127U;
    unsigned range = cj.gen_range;                   /* 0..2 octaves of jumps */
    int previous = 0;
    memset(p->step, 0, sizeof p->step);
    p->length = (uint8_t)length;
    for (unsigned i = 0; i < length; ++i) {
        /* Downbeats are more likely to sound. */
        unsigned weight = (i & 3U) == 0 ? density + 20U : density;
        if (!chance(weight > 98U ? 98U : weight)) continue;
        int degree;
        unsigned roll = cj_random() % 100U;
        if (roll < 35U) degree = 0;
        else if (roll < 55U) degree = previous;
        else degree = (int)(cj_random() % 7U) - 1;
        int note = scale_note(cj.gen_scale, degree);
        if (range && chance(25U)) note += 12 * (int)(1U + cj_random() % range);
        else if (engine == CJ_ACID && chance(10U)) note -= 12;
        p->step[i].note = (int8_t)note;
        p->step[i].flags = CJ_GATE;
        if (chance(accents)) p->step[i].flags |= CJ_ACCENT;
        if (chance(slides)) p->step[i].flags |= CJ_SLIDE;
        previous = degree;
    }
    if (!(p->step[0].flags & CJ_GATE)) { p->step[0].flags = CJ_GATE | CJ_ACCENT; p->step[0].note = 0; }
}

/* Change a few steps but keep the groove recognisable. */
CJ_SMALL void cj_pattern_mutate(struct cj_pattern *p)
{
    unsigned length = p->length ? p->length : 16;
    for (unsigned n = 0; n < 3; ++n) {
        struct cj_step *s = &p->step[cj_random() % length];
        switch (cj_random() % 5U) {
        case 0: s->flags ^= CJ_GATE; if (s->flags & CJ_GATE) s->note = (int8_t)scale_note(cj.gen_scale, (int)(cj_random() % 5U)); break;
        case 1: s->flags ^= CJ_ACCENT; break;
        case 2: s->flags ^= CJ_SLIDE; break;
        case 3: s->note = (int8_t)(s->note >= 12 ? s->note - 12 : s->note + 12); break;
        default: s->note = (int8_t)scale_note(cj.gen_scale, (int)(cj_random() % 7U)); break;
        }
    }
}

CJ_SMALL void cj_pattern_shift(struct cj_pattern *p, int delta)
{
    unsigned length = p->length ? p->length : 16;
    struct cj_step copy[CJ_STEPS];
    memcpy(copy, p->step, sizeof copy);
    for (unsigned i = 0; i < length; ++i)
        p->step[(i + length + (unsigned)(delta % (int)length + (int)length)) % length] = copy[i];
}

CJ_SMALL void cj_state_defaults(void)
{
    memset(&cj, 0, sizeof cj);
    for (unsigned e = 0; e < CJ_ENGINES; ++e)
        for (unsigned i = 0; i < CJ_PARAMS; ++i) cj.param[e][i] = cj_engines[e].param[i].def;
    for (unsigned i = 0; i < CJ_FX_PARAMS; ++i) cj.fx[i] = cj_fx_param[i].def;
    cj.engine = CJ_ACID;
    cj.tempo = 124;
    cj.swing = 8;
    cj.gate = 55;
    cj.gen_density = 80; cj.gen_accent = 60; cj.gen_slide = 55; cj.gen_scale = 0; cj.gen_range = 1;
    for (unsigned i = 0; i < CJ_PATTERNS; ++i) { cj.pat[i].length = 16; cj_pattern_clear(&cj.pat[i]); }
    cj_pattern_demo(&cj.pat[0]);
}
