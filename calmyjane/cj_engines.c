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
static const char *const octaves[] = {"-2", "-1", "0", "+1", "+2"};
static const char *const voice_counts[] = {"MONO", "2", "3", "4"};
static const char *const delay_times[] = {"1/32", "1/16", "1/16T", "1/8", "1/8D", "3/16", "1/4", "1/4D"};

/* Keep the same layout as the stock pages: three EDIT pages, ENV, then the
 * LFO button. Each engine redefines what the LFO button means. */
const struct cj_engine_desc cj_engines[CJ_ENGINES] = {
    [CJ_ACID] = {
        "BASS", "SQUELCH BASS", "MONO 303-STYLE BASS, LADDER FILTER",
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
        "LEAD", "HOOVER LEAD", "SUPERSAW, 4 VOICES, 5 SAWS EACH",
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
    "FILTER", "BUILD", "ROLL", "CRUSH", "THROW", "SQUELCH", "DENSITY", "DRIVE",
    "KILL", "RUMBLE", "GATE", "DECAY", "KICK", "SWING"};
const char *const cj_track_names[CJ_TRACKS] = {"KICK", "CLAP", "HAT", "OHAT", "PERC", "RMBL", "BASS", "LEAD"};
const uint16_t cj_track_colors[CJ_TRACKS] = {0xf800, 0xfd20, 0xffe0, 0x87e0, 0x07ff, 0xa145, 0xf81f, 0x07e0};

/* style[]: kick, clap, hats, open hat, perc pulses, rumble, bass, lead.
 *   kick 0 four-to-the-floor, 1 plus ghost, 2 bouncy/broken, 3 rolling
 *   clap 0 backbeat, 1 backbeat + ghost, 2 sparse, 3 none
 *   hats 0..3 density, open hat 0/1 offbeats/2 sparse, perc 0 or 3..7 pulses
 *   rumble 0 none, 1 offbeats, 2 rolling (the three 16ths after the kick), 3 gallop
 *   bass 0 none, 1 rolling 16ths, 2 offbeat, 3 acid line
 *   lead 0 none, 1 stabs, 2 hoover holds, 3 arp
 * chord: 0 single note, 1 minor, 2 minor 7, 3 sus4, 4 minor add9.
 * drum: tune, decay, tone, drive per KICK CLAP HAT OHAT PERC RMBL. */
#define KIT(k0, k1, k2, k3) {k0, k1, k2, k3}
const struct cj_preset cj_presets[CJ_PRESETS] = {
    {"HARD RUMBLE", "KICK, RUMBLE, OFFBEAT HATS. NOTHING ELSE", 150, 0, CJ_NEON, 43, 1, 0,
     {0, 2, 1, 1, 0, 2, 0, 0}, {M_RUMBLE, M_BUILD, M_DRIVE, M_FILTER},
     {KIT(36, 70, 60, 95), KIT(62, 50, 65, 40), KIT(78, 20, 90, 20), KIT(76, 55, 80, 10), KIT(50, 30, 70, 40), KIT(40, 60, 35, 90)},
     {127, 85, 80, 70, 70, 110, 100, 80}, {0, 20, 0, 15, 20, 0, 0, 40}, {1, 40, 70, 0}},
    {"ACID HARD", "DISTORTED 303 ROLLING UNDER THE KICK", 148, 0, CJ_NEON, 45, 1, 0,
     {0, 0, 2, 1, 0, 0, 3, 0}, {M_SQUELCH, M_BUILD, M_FILTER, M_CRUSH},
     {KIT(38, 60, 55, 90), KIT(64, 45, 60, 40), KIT(80, 18, 95, 20), KIT(78, 55, 85, 10), KIT(50, 30, 70, 40), KIT(40, 55, 40, 80)},
     {127, 85, 82, 70, 70, 80, 115, 70}, {0, 20, 5, 15, 25, 0, 20, 40}, {3, 50, 80, 0}},
    {"ROLLING", "KICK AND ROLLING 16TH BASS, PURE DRIVE", 145, 0, CJ_NEON, 41, 0, 0,
     {0, 2, 2, 1, 0, 0, 1, 0}, {M_FILTER, M_BUILD, M_SQUELCH, M_DENSITY},
     {KIT(38, 55, 55, 80), KIT(62, 45, 60, 30), KIT(78, 20, 90, 15), KIT(76, 50, 80, 10), KIT(50, 30, 70, 40), KIT(40, 50, 40, 70)},
     {127, 85, 80, 70, 70, 80, 112, 70}, {0, 20, 5, 15, 25, 0, 0, 40}, {1, 40, 70, 0}},
    {"INDUSTRIAL", "MAXIMUM DISTORTION, METAL HITS", 152, 0, CJ_NEON, 42, 1, 0,
     {0, 0, 3, 1, 6, 1, 2, 0}, {M_DRIVE, M_CRUSH, M_BUILD, M_KILL},
     {KIT(34, 65, 40, 127), KIT(56, 55, 50, 90), KIT(74, 22, 85, 70), KIT(72, 60, 75, 50), KIT(40, 40, 60, 90), KIT(36, 60, 30, 110)},
     {127, 95, 80, 70, 85, 100, 100, 70}, {0, 25, 5, 15, 30, 0, 0, 40}, {5, 55, 80, 0}},
    {"SCHRANZ", "LOOPY, PERCUSSIVE, FAST AND RELENTLESS", 155, 6, CJ_NEON, 44, 0, 0,
     {3, 1, 3, 1, 7, 1, 2, 0}, {M_DENSITY, M_BUILD, M_DRIVE, M_FILTER},
     {KIT(40, 50, 55, 100), KIT(68, 45, 70, 50), KIT(82, 16, 100, 40), KIT(78, 50, 90, 30), KIT(62, 25, 85, 60), KIT(42, 50, 40, 90)},
     {127, 90, 85, 72, 95, 90, 95, 70}, {0, 15, 5, 10, 25, 0, 0, 30}, {1, 40, 70, 0}},
    {"HOOVER", "KICK, BASS AND ONE SCREAMING LEAD", 150, 0, CJ_NEON, 45, 0, 1,
     {0, 0, 2, 1, 0, 2, 2, 2}, {M_BUILD, M_GATE, M_FILTER, M_RUMBLE},
     {KIT(36, 60, 55, 90), KIT(62, 55, 60, 40), KIT(78, 20, 90, 20), KIT(76, 60, 80, 10), KIT(50, 30, 70, 40), KIT(40, 55, 40, 85)},
     {127, 85, 78, 70, 70, 95, 100, 92}, {0, 20, 5, 15, 25, 0, 0, 55}, {4, 55, 85, 0}},
    {"DARK TUNNEL", "SLOWER, DARK, RUMBLE AND ECHOES", 140, 0, CJ_NEON, 40, 1, 0,
     {1, 2, 1, 2, 4, 2, 2, 1}, {M_RUMBLE, M_FILTER, M_THROW, M_BUILD},
     {KIT(34, 75, 45, 80), KIT(58, 65, 45, 30), KIT(70, 25, 70, 10), KIT(70, 70, 65, 10), KIT(40, 45, 45, 40), KIT(36, 70, 30, 90)},
     {127, 75, 72, 65, 70, 115, 95, 75}, {0, 40, 15, 30, 50, 0, 0, 80}, {5, 70, 100, 0}},
    {"BOUNCE", "BROKEN KICK, ACID BOUNCE, TIGHT", 146, 8, CJ_NEON, 46, 0, 0,
     {2, 0, 2, 2, 5, 3, 3, 0}, {M_SQUELCH, M_BUILD, M_KICK, M_DRIVE},
     {KIT(40, 55, 60, 85), KIT(64, 45, 65, 35), KIT(80, 18, 95, 15), KIT(78, 50, 85, 10), KIT(56, 28, 75, 40), KIT(42, 50, 40, 80)},
     {127, 85, 80, 70, 80, 90, 110, 70}, {0, 20, 5, 15, 30, 0, 15, 40}, {3, 45, 75, 0}},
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
    case T_RMBL:
        for (unsigned i = 0; i < 16U; ++i) {
            unsigned q = i & 3U;
            if ((st[5] == 1 && q == 2U) || (st[5] == 2 && q != 0U) || (st[5] == 3 && q >= 2U))
                hit(p, t, i, 0, q == 2U ? CJ_ACCENT : 0);
        }
        break;
    case T_ACID: {
        if (st[6] == 1 || st[6] == 2) {
            /* Rolling: the three 16ths after every kick; offbeat: only the "and". */
            int fifth = chance(30) ? 7 : 0;
            for (unsigned i = 0; i < 16U; ++i) {
                unsigned q = i & 3U;
                if (q == 0U || (st[6] == 2 && q != 2U)) continue;
                int note = (i >= 12U && fifth) ? fifth : 0;
                if (chance(12)) note += 12;
                hit(p, t, i, note, q == 2U ? CJ_ACCENT : 0);
            }
            break;
        }
        if (st[6] != 3) break;
        int previous = 0;
        for (unsigned i = 0; i < 16U; ++i) {
            if (!chance((i & 3U) == 0 ? 85U : 70U)) continue;
            int degree;
            unsigned roll = pick(100);
            if (roll < 40U) degree = 0;
            else if (roll < 60U) degree = previous;
            else degree = (int)pick(5) - 1;
            int note = scale_note(degree);
            if (chance(20)) note += 12;
            hit(p, t, i, note, (chance(35) ? CJ_ACCENT : 0) | (chance(30) ? CJ_SLIDE : 0));
            previous = degree;
        }
        if (!(p->step[t][0].flags & CJ_GATE)) hit(p, t, 0, 0, CJ_ACCENT);
        break;
    }
    case T_SYNTH: {
        int note = scale_note(chance(60) ? 0 : (int)pick(4) - 1);
        if (st[7] == 1) {
            unsigned bits = euclid(3, pick(8));
            for (unsigned i = 0; i < 16U; ++i) if (bits & (1U << i)) hit(p, t, i, note, chance(40) ? CJ_ACCENT : 0);
        }
        if (st[7] == 2) { hit(p, t, 0, note, CJ_SLIDE | CJ_ACCENT); if (chance(60)) hit(p, t, 10, scale_note(chance(50) ? 2 : -1), CJ_SLIDE); }
        if (st[7] == 3)
            for (unsigned i = 0; i < 16U; ++i)
                if (chance(60)) hit(p, t, i, scale_note((int)((i * 3U) % 7U)) + (chance(25) ? 12 : 0), 0);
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
            else s->note = (int8_t)(cj.style[6] == 3 ? scale_note((int)pick(7) - 1) : s->note ? 0 : chance(50) ? 12 : 7);
            if (cj.style[6] != 3 && !(i & 3U)) s->flags = 0;          /* keep the kick slot free */
            if (cj.style[6] == 3 && (s->flags & CJ_GATE) == 0 && i == 0) s->flags |= CJ_GATE;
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
        case 6: if (cj.style[5] && (i & 3U)) p->step[T_RMBL][i].flags ^= CJ_GATE; break;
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
        {28, 60, 40, 60}, {26, 115, 100, 90}, {22, 70, 55, 70}, {24, 80, 60, 110},
        {30, 70, 50, 80}, {24, 60, 45, 70}, {20, 60, 40, 60}, {28, 105, 90, 80}};
    uint8_t *a = cj.param[CJ_ACID];
    a[0] = acid[cj.preset][0]; a[1] = acid[cj.preset][1]; a[2] = acid[cj.preset][2]; a[8] = acid[cj.preset][3];
    if (pr->style[6] != 3) { a[3] = 35; a[12] = 60; a[6] = 20; }    /* tight rolling bass */
    /* Hoover-ish lead: wide detune, fast attack, a little vibrato. */
    uint8_t *n = cj.param[CJ_NEON];
    n[0] = 110; n[1] = 120; n[2] = 40; n[4] = 95; n[5] = 30; n[6] = 50; n[8] = 20; n[9] = 3;
    n[12] = 4; n[13] = 70; n[14] = 100; n[15] = 45; n[16] = 60; n[17] = 25;
    memcpy(cj.drum, pr->drum, sizeof cj.drum);
    memcpy(cj.level, pr->level, sizeof cj.level);
    memcpy(cj.send, pr->send, sizeof cj.send);
    memcpy(cj.fx, pr->fx, sizeof cj.fx);
    memcpy(cj.style, pr->style, sizeof cj.style);
    memcpy(cj.macro_id, pr->macro, sizeof cj.macro_id);
    for (unsigned m = 0; m < CJ_MACROS; ++m) {
        unsigned id = cj.macro_id[m];
        cj.macro[m] = (uint8_t)(id == M_FILTER || id == M_DENSITY || id == M_DECAY || id == M_KICK ? 64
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
            /* Breakdown: no kick, rumble, clap or bass. Hats and lead stay. */
            cj_track_clear(&p[i], T_KICK);
            cj_track_clear(&p[i], T_RMBL);
            cj_track_clear(&p[i], T_CLAP);
            cj_track_clear(&p[i], T_ACID);
            if (!cj.style[7]) { unsigned keep = cj.style[7]; cj.style[7] = 2; gen_track(&p[i], T_SYNTH); cj.style[7] = (uint8_t)keep; }
        } else if (i == 5) {
            /* Build: hats and bass back, kick still out, snare roll up. */
            p[i] = p[3];
            cj_track_clear(&p[i], T_KICK);
            cj_track_clear(&p[i], T_RMBL);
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
