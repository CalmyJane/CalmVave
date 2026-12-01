/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave: synth engine descriptions, groovebox presets and the groove
 * generator. Everything here runs on the control task. */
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
    {"TIME", 7, 4, CJ_LIST, delay_times}, {"FDBK", 127, 55, CJ_NUM, 0},
    {"RETURN", 127, 90, CJ_NUM, 0}, {"CRUSH", 127, 0, CJ_OFF_NUM, 0},
};
const struct cj_param cj_drum_param[CJ_DRUM_PARAMS] = {
    {"TUNE", 127, 64, CJ_NUM, 0}, {"DECAY", 127, 64, CJ_NUM, 0},
    {"TONE", 127, 64, CJ_NUM, 0}, {"DRIVE", 127, 20, CJ_NUM, 0},
};
const char *const cj_scale_names[CJ_SCALES] = {
    "MINOR", "PHRYG", "DORIAN", "PENTA", "BLUES", "MAJOR", "HARM", "CHROM"};
const char *const cj_macro_names[M_COUNT] = {
    "FILTER", "HIPASS", "ROLL", "CRUSH", "THROW", "ACID", "DENSITY", "DRIVE",
    "KILL", "RISER", "GATE", "DECAY", "PITCH", "SWING"};
const char *const cj_track_names[CJ_TRACKS] = {"KICK", "CLAP", "HAT", "OHAT", "PERC", "RIDE", "ACID", "SYNTH"};
const uint16_t cj_track_colors[CJ_TRACKS] = {0xf800, 0xfd20, 0xffe0, 0x87e0, 0x07ff, 0x041f, 0xf81f, 0xa81f};

/* style[]: kick, clap, hats, open hat, perc pulses, ride, acid density, synth rhythm.
 *   kick 0 four-to-the-floor, 1 plus ghost, 2 broken, 3 rolling
 *   clap 0 backbeat, 1 backbeat + ghost, 2 sparse, 3 rim on offbeats
 *   hats 0..3 density, open hat 0/1 offbeats/2 sparse, perc 0 or 3..7 pulses
 *   ride 0/1 offbeats/2 16ths, acid 0..3, synth 0 none/1 dub/2 stabs/3 pads/4 arp
 * chord: 0 single note, 1 minor, 2 minor 7, 3 sus4, 4 minor add9 */
#define KIT(k0, k1, k2, k3) {k0, k1, k2, k3}
const struct cj_preset cj_presets[CJ_PRESETS] = {
    {"WAREHOUSE", "909 DRIVE, ACID UNDER CHORDS", 130, 6, CJ_NEON, 48, 0, 2,
     {0, 0, 2, 1, 5, 1, 2, 1}, {M_FILTER, M_ROLL, M_THROW, M_KILL},
     {KIT(40, 60, 50, 35), KIT(60, 55, 60, 10), KIT(70, 25, 80, 0), KIT(70, 70, 70, 0), KIT(50, 40, 60, 10), KIT(60, 90, 60, 0)},
     {120, 95, 80, 72, 85, 55, 100, 70}, {0, 30, 10, 25, 45, 10, 15, 60}, {4, 55, 90, 0}},
    {"ACID RAIN", "SQUELCHY 303 OVER A PUMPING KICK", 136, 0, CJ_FOLD, 45, 1, 0,
     {1, 0, 3, 1, 0, 0, 3, 0}, {M_ACIDM, M_HIPASS, M_ROLL, M_CRUSH},
     {KIT(38, 55, 45, 50), KIT(64, 45, 55, 20), KIT(76, 20, 90, 0), KIT(76, 60, 80, 0), KIT(50, 40, 60, 10), KIT(60, 90, 60, 0)},
     {120, 90, 82, 70, 70, 50, 115, 60}, {0, 25, 5, 20, 30, 10, 25, 40}, {5, 60, 90, 0}},
    {"DUB CHORDS", "OFFBEAT CHORDS INTO LONG ECHOES", 122, 10, CJ_NEON, 50, 2, 2,
     {0, 2, 1, 2, 3, 0, 0, 1}, {M_THROW, M_FILTER, M_DENSITY, M_GATE},
     {KIT(36, 75, 35, 20), KIT(58, 70, 45, 5), KIT(66, 30, 60, 0), KIT(66, 80, 55, 0), KIT(44, 50, 40, 10), KIT(60, 90, 60, 0)},
     {115, 70, 70, 65, 75, 50, 90, 95}, {0, 40, 15, 30, 55, 20, 10, 100}, {6, 75, 110, 0}},
    {"HARDGROOVE", "FAST, LOOPY AND PERCUSSIVE", 142, 12, CJ_FOLD, 47, 0, 0,
     {3, 1, 3, 1, 7, 2, 1, 2}, {M_DENSITY, M_ROLL, M_DRIVE, M_HIPASS},
     {KIT(42, 50, 55, 60), KIT(68, 45, 70, 25), KIT(80, 18, 95, 10), KIT(78, 55, 85, 5), KIT(60, 30, 75, 30), KIT(66, 70, 70, 0)},
     {120, 92, 85, 72, 95, 65, 85, 65}, {0, 20, 5, 15, 30, 10, 10, 30}, {3, 45, 80, 0}},
    {"MINIMAL", "CLICKS, BLEEPS AND SPACE", 126, 14, CJ_FOLD, 52, 3, 0,
     {1, 2, 2, 2, 5, 1, 1, 4}, {M_DENSITY, M_THROW, M_FILTER, M_DECAY},
     {KIT(46, 45, 60, 15), KIT(70, 35, 75, 0), KIT(84, 15, 100, 0), KIT(80, 45, 90, 0), KIT(70, 25, 90, 0), KIT(70, 60, 80, 0)},
     {118, 80, 75, 65, 95, 55, 80, 90}, {0, 35, 15, 30, 55, 20, 20, 70}, {2, 60, 90, 0}},
    {"INDUSTRIAL", "DISTORTED KICKS, METAL, GRIT", 140, 0, CJ_NEON, 44, 1, 1,
     {2, 0, 3, 1, 6, 0, 2, 2}, {M_DRIVE, M_CRUSH, M_ROLL, M_KILL},
     {KIT(34, 65, 35, 110), KIT(56, 60, 50, 70), KIT(72, 22, 85, 50), KIT(70, 65, 75, 40), KIT(40, 45, 50, 80), KIT(56, 95, 55, 30)},
     {120, 100, 80, 70, 90, 50, 100, 70}, {0, 30, 10, 25, 35, 15, 15, 40}, {5, 65, 85, 0}},
    {"RAVE STABS", "STABS, BUILDS AND DROPS", 138, 0, CJ_NEON, 53, 0, 1,
     {0, 0, 2, 1, 0, 1, 1, 2}, {M_RISER, M_GATE, M_ROLL, M_FILTER},
     {KIT(40, 60, 50, 40), KIT(62, 60, 60, 15), KIT(72, 25, 80, 0), KIT(72, 70, 70, 0), KIT(50, 40, 60, 10), KIT(62, 85, 62, 0)},
     {120, 95, 75, 72, 70, 55, 85, 100}, {0, 30, 10, 25, 30, 10, 15, 50}, {4, 55, 90, 0}},
    {"DEEP STRINGS", "PLUCKED STRINGS, ROLLING GROOVE", 124, 8, CJ_STRING, 48, 2, 4,
     {1, 2, 1, 2, 4, 1, 1, 4}, {M_THROW, M_FILTER, M_PITCH, M_RISER},
     {KIT(38, 70, 40, 20), KIT(60, 65, 50, 5), KIT(68, 28, 65, 0), KIT(68, 75, 60, 0), KIT(46, 45, 45, 10), KIT(60, 90, 58, 0)},
     {115, 75, 70, 65, 80, 50, 85, 105}, {0, 35, 15, 30, 45, 20, 15, 80}, {5, 60, 100, 0}},
};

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
static CJ_SMALL unsigned chance(unsigned percent) { return cj_random() % 100U < percent; }
static CJ_SMALL unsigned pick(unsigned n) { return cj_random() % n; }

static CJ_SMALL int scale_note(int degree)
{
    const uint8_t *s = scale_steps[cj.scale % CJ_SCALES];
    int count = 0;
    while (count < 12 && s[count] != 255) ++count;
    int octave = degree >= 0 ? degree / count : -((-degree + count - 1) / count);
    return octave * 12 + s[degree - octave * count];
}
static CJ_SMALL void hit(struct cj_pattern *p, unsigned t, unsigned i, int note, unsigned flags)
{
    p->step[t][i & 15U].note = (int8_t)note;
    p->step[t][i & 15U].flags = (uint8_t)(flags | CJ_GATE);
}
CJ_SMALL void cj_track_clear(struct cj_pattern *p, unsigned track)
{
    memset(p->step[track], 0, sizeof p->step[track]);
}
/* Bjorklund-style even spread of k pulses over 16 steps, rotated. */
static CJ_SMALL unsigned euclid(unsigned k, unsigned rotation)
{
    unsigned bits = 0;
    for (unsigned i = 0; i < 16U; ++i)
        if ((i * k) % 16U < k) bits |= 1U << ((i + rotation) & 15U);
    return bits;
}

static CJ_SMALL void gen_track(struct cj_pattern *p, unsigned t)
{
    const uint8_t *st = cj.style;
    cj_track_clear(p, t);
    p->length[t] = 16;
    switch (t) {
    case T_KICK:
        if (st[0] == 2) { hit(p, t, 0, 0, CJ_ACCENT); hit(p, t, 6, 0, 0); hit(p, t, 10, 0, 0); if (chance(60)) hit(p, t, 13, 0, 0); }
        else {
            for (unsigned i = 0; i < 16U; i += 4U) hit(p, t, i, 0, CJ_ACCENT);
            if (st[0] == 1 && chance(70)) hit(p, t, chance(50) ? 14 : 3, 0, 0);
            if (st[0] == 3) { hit(p, t, chance(50) ? 7 : 15, 0, 0); if (chance(40)) hit(p, t, 10, 0, 0); }
        }
        break;
    case T_CLAP:
        if (st[1] == 3) { for (unsigned i = 2; i < 16U; i += 4U) if (chance(70)) hit(p, t, i, 0, 0); }
        else if (st[1] == 2) hit(p, t, 12, 0, CJ_ACCENT);
        else { hit(p, t, 4, 0, CJ_ACCENT); hit(p, t, 12, 0, CJ_ACCENT); if (st[1] == 1 && chance(70)) hit(p, t, chance(50) ? 15 : 7, 0, 0); }
        break;
    case T_HAT:
        for (unsigned i = 0; i < 16U; ++i) {
            unsigned offbeat = (i & 3U) == 2U;
            if (st[2] == 1 && offbeat) hit(p, t, i, 0, 0);
            if (st[2] >= 2 && (offbeat || chance(st[2] == 3 ? 85 : 55))) hit(p, t, i, 0, offbeat ? CJ_ACCENT : 0);
        }
        if (st[2] == 3) for (unsigned n = 0; n < 2U; ++n) p->step[t][pick(16)].flags |= CJ_RATCHET;
        break;
    case T_OHAT:
        if (st[3] == 1) for (unsigned i = 2; i < 16U; i += 4U) hit(p, t, i, 0, 0);
        if (st[3] == 2) { hit(p, t, 6, 0, 0); if (chance(60)) hit(p, t, 14, 0, 0); }
        break;
    case T_PERC:
        if (st[4]) {
            static const int8_t notes[6] = {0, 3, 5, 7, 10, 12};
            unsigned bits = euclid(st[4], pick(16));
            for (unsigned i = 0; i < 16U; ++i)
                if (bits & (1U << i)) hit(p, t, i, notes[pick(6)], chance(30) ? CJ_ACCENT : 0);
            if (st[4] >= 6) p->length[t] = 12;    /* polymetric loop against the kick */
        }
        break;
    case T_RIDE:
        for (unsigned i = 0; i < 16U; ++i) {
            if (st[5] == 1 && (i & 3U) == 2U) hit(p, t, i, 0, 0);
            if (st[5] == 2) hit(p, t, i, 0, (i & 3U) == 0 ? CJ_ACCENT : 0);
        }
        break;
    case T_ACID: {
        if (!st[6]) break;
        unsigned density = 40U + st[6] * 15U;
        int previous = 0;
        for (unsigned i = 0; i < 16U; ++i) {
            if (!chance((i & 3U) == 0 ? density + 15U : density)) continue;
            int degree;
            unsigned roll = pick(100);
            if (roll < 35U) degree = 0;
            else if (roll < 55U) degree = previous;
            else degree = (int)pick(7) - 1;
            int note = scale_note(degree);
            if (chance(20)) note += 12;
            hit(p, t, i, note, (chance(35) ? CJ_ACCENT : 0) | (chance(30) ? CJ_SLIDE : 0));
            previous = degree;
        }
        if (!(p->step[t][0].flags & CJ_GATE)) hit(p, t, 0, 0, CJ_ACCENT);
        break;
    }
    case T_SYNTH: {
        int degree = chance(60) ? 0 : (int)pick(5) - 1;
        int note = scale_note(degree);
        if (st[7] == 1) { hit(p, t, chance(50) ? 2 : 3, note, 0); hit(p, t, chance(50) ? 10 : 11, note, CJ_ACCENT); }
        if (st[7] == 2) {
            unsigned bits = euclid(chance(50) ? 5 : 3, pick(8));
            for (unsigned i = 0; i < 16U; ++i) if (bits & (1U << i)) hit(p, t, i, note, chance(40) ? CJ_ACCENT : 0);
        }
        if (st[7] == 3) { hit(p, t, 0, note, CJ_SLIDE); hit(p, t, 8, scale_note(degree + (chance(50) ? 2 : -1)), CJ_SLIDE); }
        if (st[7] == 4)
            for (unsigned i = 0; i < 16U; ++i)
                if (chance(55)) hit(p, t, i, scale_note((int)((i * 3U + (unsigned)degree) % 7U)) + (chance(25) ? 12 : 0), 0);
        break;
    }
    default: break;
    }
}

CJ_SMALL void cj_generate(struct cj_pattern *p, int only_track)
{
    for (unsigned t = 0; t < CJ_TRACKS; ++t)
        if (only_track < 0 || (unsigned)only_track == t) gen_track(p, t);
}

/* Keep the backbone (kick and clap mostly) and move the details around, so a
 * groove keeps progressing without losing its identity. */
CJ_SMALL void cj_variation(struct cj_pattern *p, unsigned strength)
{
    unsigned actions = 1U + strength + pick(2);
    for (unsigned n = 0; n < actions; ++n) {
        unsigned i = pick(16);
        switch (pick(9)) {
        case 0: case 1: {
            struct cj_step *s = &p->step[T_HAT][i];
            if ((i & 3U) != 2U) s->flags ^= CJ_GATE;
            else s->flags ^= CJ_RATCHET;
            break;
        }
        case 2: if (cj.style[4]) gen_track(p, T_PERC); break;
        case 3: {
            struct cj_step *s = &p->step[T_ACID][i];
            unsigned what = pick(4);
            if (what == 0) s->flags ^= CJ_GATE;
            else if (what == 1) s->flags ^= CJ_SLIDE;
            else if (what == 2) s->flags ^= CJ_ACCENT;
            else s->note = (int8_t)scale_note((int)pick(7) - 1);
            if (cj.style[6] && (s->flags & CJ_GATE) == 0 && i == 0) s->flags |= CJ_GATE;
            break;
        }
        case 4: if ((i & 3U) == 2U) p->step[T_OHAT][i].flags ^= CJ_GATE; break;
        case 5: {
            if (!cj.style[7]) break;
            /* Move one synth hit by a step, or change its chord. */
            for (unsigned j = 0; j < 16U; ++j) {
                unsigned at = (i + j) & 15U;
                if (!(p->step[T_SYNTH][at].flags & CJ_GATE)) continue;
                if (chance(50)) { struct cj_step s = p->step[T_SYNTH][at]; p->step[T_SYNTH][at].flags = 0; p->step[T_SYNTH][(at + (chance(50) ? 1U : 15U)) & 15U] = s; }
                else p->step[T_SYNTH][at].note = (int8_t)scale_note((int)pick(6) - 1);
                break;
            }
            break;
        }
        case 6: if (cj.style[5]) p->step[T_RIDE][i].flags ^= CJ_GATE; break;
        case 7: if (cj.style[0] != 2 && chance(30)) { unsigned g = chance(50) ? 14U : 7U; p->step[T_KICK][g].flags ^= CJ_GATE; } break;
        default: if (chance(40)) { unsigned g = chance(50) ? 15U : 7U; p->step[T_CLAP][g].flags ^= CJ_GATE; } break;
        }
    }
}

/* A small song: 1-4 progress, 5 breakdown, 6 build, 7-8 peak. */
CJ_SMALL void cj_preset_load(unsigned index)
{
    const struct cj_preset *pr = &cj_presets[index % CJ_PRESETS];
    cj.preset = (uint8_t)(index % CJ_PRESETS);
    cj.engine = pr->engine;
    for (unsigned e = 0; e < CJ_ENGINES; ++e)
        for (unsigned i = 0; i < CJ_PARAMS; ++i) cj.param[e][i] = cj_engines[e].param[i].def;
    /* Character of the bass per preset. */
    static const uint8_t acid[CJ_PRESETS][4] = {
        {30, 92, 70, 40}, {24, 112, 95, 70}, {40, 70, 50, 20}, {34, 95, 80, 60},
        {44, 80, 60, 25}, {26, 100, 85, 110}, {36, 85, 70, 45}, {38, 75, 60, 30}};
    cj.param[CJ_ACID][0] = acid[cj.preset][0]; cj.param[CJ_ACID][1] = acid[cj.preset][1];
    cj.param[CJ_ACID][2] = acid[cj.preset][2]; cj.param[CJ_ACID][8] = acid[cj.preset][3];
    if (cj.engine == CJ_NEON) { cj.param[CJ_NEON][9] = 2; cj.param[CJ_NEON][15] = pr->style[7] == 1 ? 70 : 40; }
    memcpy(cj.drum, pr->drum, sizeof cj.drum);
    memcpy(cj.level, pr->level, sizeof cj.level);
    memcpy(cj.send, pr->send, sizeof cj.send);
    memcpy(cj.fx, pr->fx, sizeof cj.fx);
    memcpy(cj.style, pr->style, sizeof cj.style);
    memcpy(cj.macro_id, pr->macro, sizeof cj.macro_id);
    for (unsigned m = 0; m < CJ_MACROS; ++m) {
        unsigned id = cj.macro_id[m];
        cj.macro[m] = (uint8_t)(id == M_FILTER || id == M_DENSITY || id == M_DECAY || id == M_PITCH ? 64
                                : id == M_SWING ? pr->swing * 2U : 0);
    }
    cj.tempo = pr->tempo;
    cj.swing = pr->swing;
    cj.gate = 55;
    cj.root = pr->root;
    cj.scale = pr->scale;
    cj.chord = pr->chord;
    cj.mute = 0;
    struct cj_pattern *p = cj.pat;
    cj_generate(&p[0], -1);
    for (unsigned i = 1; i < CJ_PATTERNS; ++i) {
        p[i] = p[i - 1];
        if (i == 4) {
            /* Breakdown: no kick, no clap, open space for the synth. */
            cj_track_clear(&p[i], T_KICK);
            cj_track_clear(&p[i], T_CLAP);
            cj_track_clear(&p[i], T_HAT);
            if (!cj.style[7]) { unsigned keep = cj.style[7]; cj.style[7] = 3; gen_track(&p[i], T_SYNTH); cj.style[7] = (uint8_t)keep; }
        } else if (i == 5) {
            /* Build: back from the breakdown with a snare roll. */
            p[i] = p[3];
            cj_track_clear(&p[i], T_KICK);
            for (unsigned s = 0; s < 16U; ++s) hit(&p[i], T_CLAP, s, 0, s >= 12U ? CJ_RATCHET | CJ_ACCENT : (s & 1U) ? 0 : CJ_ACCENT);
        } else if (i == 6) {
            p[i] = p[3];
            cj_variation(&p[i], 2);
        } else cj_variation(&p[i], i >= 6 ? 2U : 1U);
    }
    cj.pattern = cj.next_pattern = 0;
}

CJ_SMALL void cj_state_defaults(void)
{
    memset(&cj, 0, sizeof cj);
    cj.evolve = 1;
    cj_preset_load(0);
}
