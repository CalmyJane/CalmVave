/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave: Calmy Jane audio path.
 *
 * The groovebox audio: six synthesized drum voices, the ACID bass, one of
 * three synth engines (NEON, FOLD, STRING) on the SYNTH track, an 8-track
 * step sequencer with ratchets, rolls and fills, the macro master chain
 * (DJ filter, high-pass, kill, riser, drive, crush, ping-pong delay) and the
 * greeting sample.
 * Everything reachable from cj_render() lives in internal SRAM because the
 * audio interrupt must keep running while Flash is being programmed. No libm,
 * no doubles, no 64-bit division on the audio path. */
#include "cj_int.h"
#include "fm1_block.h"
#include <string.h>

#define CJ_INLINE static inline __attribute__((always_inline))
#define SR 44100.0f
#define INV_SR (1.0f / 44100.0f)
#define PI 3.14159265f

#define CJ_HELLO_RATE 16000
#ifdef CJ_OVERLAY
/* On hardware the greeting stays in Flash, read through the same mapped
 * window the stock sampler streams from inside its audio interrupt. */
static const uint8_t *cj_hello_adpcm;
static unsigned cj_hello_samples;
void cj_hello_set(const uint8_t *adpcm, unsigned bytes) { cj_hello_adpcm = adpcm; cj_hello_samples = adpcm ? bytes * 2U : 0; }
#define CJ_HELLO_SAMPLES cj_hello_samples
#else
#include "cj_hello.inc"
void cj_hello_set(const uint8_t *adpcm, unsigned bytes) { (void)adpcm; (void)bytes; }
#endif

/* ------------------------------------------------------------------ math */
CJ_INLINE int ifloor(float x) { int i = (int)x; return x < (float)i ? i - 1 : i; }
CJ_INLINE float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
CJ_INLINE float fexp2(float x)
{
    x = clampf(x, -60.0f, 30.0f);
    int i = ifloor(x);
    float f = x - (float)i;
    float p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * 0.0096181f)));
    union { float f; int32_t i; } u;
    u.f = p;
    u.i += i << 23;
    return u.f;
}
CJ_INLINE float mtof(float note) { return 440.0f * fexp2((note - 69.0f) * (1.0f / 12.0f)); }
/* tan(pi * f / SR) for the TPT filters, Pade approximation, f clamped. */
CJ_INLINE float prewarp(float hz)
{
    float x = clampf(hz, 10.0f, 18000.0f) * (PI * INV_SR);
    float x2 = x * x;
    return x * (15.0f - x2) / (15.0f - 6.0f * x2);
}
CJ_INLINE float soft(float x)
{
    x = clampf(x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
/* Sine of 2*pi*phase, phase any real; parabolic approximation. */
CJ_INLINE float fsin(float phase)
{
    float p = phase - (float)ifloor(phase);
    float x = p < 0.5f ? p * 4.0f - 1.0f : 3.0f - p * 4.0f;  /* triangle -1..1 */
    return x * (1.5f - 0.5f * x * x);
}
CJ_INLINE float poly_blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
CJ_INLINE float saw(float phase, float dt) { return 2.0f * phase - 1.0f - poly_blep(phase, dt); }
CJ_INLINE float square(float phase, float dt)
{
    float half = phase + 0.5f;
    if (half >= 1.0f) half -= 1.0f;
    return (phase < 0.5f ? 1.0f : -1.0f) + poly_blep(phase, dt) - poly_blep(half, dt);
}
/* Per-sample decay multiplier reaching 1/e after seconds. Block rate only. */
CJ_INLINE float decay_coef(float seconds)
{
    if (seconds < 0.0005f) seconds = 0.0005f;
    return fexp2(-1.442695f * INV_SR / seconds);
}
CJ_INLINE float flog2(float x)
{
    union { float f; int32_t i; } u;
    u.f = x;
    float e = (float)(((u.i >> 23) & 255) - 127);
    u.i = (u.i & 0x007fffff) | 0x3f800000;
    float m = u.f;
    return e + (-1.7417939f + (2.8212026f + (-1.4699568f + (0.44717955f - 0.056570851f * m) * m) * m) * m);
}
/* 0..127 knob to an exponential time range. */
CJ_INLINE float knob_time(unsigned v, float lo, float hi)
{
    return lo * fexp2((float)v * (1.0f / 127.0f) * flog2(hi / lo));
}
static uint32_t noise_state = 22222U;
CJ_INLINE float noise(void)
{
    noise_state = noise_state * 1664525U + 1013904223U;
    return (float)(int32_t)noise_state * (1.0f / 2147483648.0f);
}
CJ_INLINE float p01(unsigned v) { return (float)v * (1.0f / 127.0f); }

/* ----------------------------------------------------------- event queue */
/* One single-producer/single-consumer ring per producer: the panel task
 * and the MIDI routing task each own one; the audio ISR consumes both. */
enum { EVENTS = 64 };
struct event_ring {
    struct { uint8_t type, a, b; } e[EVENTS];
    volatile unsigned read, write;
};
static struct event_ring rings[2];
static volatile unsigned audio_on;

static int push(struct event_ring *q, uint8_t type, uint8_t a, uint8_t b)
{
    unsigned w = q->write, next = (w + 1U) % EVENTS;
    if (next == q->read) return -1;
    q->e[w].type = type; q->e[w].a = a; q->e[w].b = b;
#ifndef FM1_HOST_TEST
    __asm__ volatile("csync" ::: "memory");
#endif
    q->write = next;
    return 0;
}
int cj_event(uint8_t type, uint8_t a, uint8_t b) { return push(&rings[0], type, a, b); }
int cj_event_midi(uint8_t type, uint8_t a, uint8_t b) { return push(&rings[1], type, a, b); }
FM1_AUDIO_CODE unsigned cj_audio_active(void) { return audio_on; }
void cj_set_audio_active(unsigned on) { audio_on = on; }

/* -------------------------------------------------------------- shared */
static float lfo_phase, lfo_value, lfo_hold;
static float acid_lfo, acid_hold;
/* Macro offsets, refreshed by the master section once per block. */
static float acid_cut_add, acid_res_add, acid_env_add, pitch_add;
static float drift_phase;
static unsigned cur_engine;
static float out_l[FM1_BLOCK_FRAMES], out_r[FM1_BLOCK_FRAMES];

/* Musical rate for the synced wobble: bars/beats at the current tempo. */
static const float sync_beats[8] FM1_AUDIO_DATA = {16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f};
CJ_INLINE float lfo_shape(float phase, unsigned shape, float *hold, float previous)
{
    switch (shape) {
    case 1: return 1.0f - 2.0f * phase;
    case 2: return phase < 0.5f ? 1.0f : -1.0f;
    case 3: return phase < previous ? (*hold = noise()) : *hold;
    default: return phase < 0.5f ? phase * 4.0f - 1.0f : 3.0f - phase * 4.0f;
    }
}

/* ================================================================ ACID */
static struct {
    float phase, sub, pitch, target, glide;
    float s[4];
    float fenv, aenv, acc, accent;
    float hp;
    uint8_t gate, sliding, astage;
    int8_t stack[8];
    uint8_t count;
} acid;

static FM1_AUDIO_CODE void acid_trigger(int note, float velocity, unsigned legato)
{
    acid.target = (float)note;
    if (legato && acid.gate) {
        acid.sliding = 1;
    } else {
        acid.sliding = 0;
        acid.pitch = (float)note;
        acid.fenv = 1.0f;
        acid.astage = 0;
    }
    acid.accent = velocity > 0.9f ? 1.0f : 0.0f;
    if (acid.accent > 0.0f) acid.acc = acid.acc * 0.4f + 1.0f; /* consecutive accents build up */
    acid.gate = 1;
}
static FM1_AUDIO_CODE void acid_on(int note, float velocity, unsigned legato)
{
    unsigned i = 0;
    while (i < acid.count && acid.stack[i] != note) ++i;
    if (i == acid.count && acid.count < 8) acid.stack[acid.count++] = (int8_t)note;
    /* Overlapping keys play legato, as on the original box. */
    acid_trigger(note, velocity, legato || acid.count > 1);
}
static FM1_AUDIO_CODE void acid_off(int note)
{
    unsigned i = 0;
    while (i < acid.count && acid.stack[i] != note) ++i;
    if (i == acid.count) return;
    for (; i + 1 < acid.count; ++i) acid.stack[i] = acid.stack[i + 1];
    --acid.count;
    if (acid.count) {
        acid.target = (float)acid.stack[acid.count - 1];
        acid.sliding = 1;
    } else acid.gate = 0;
}
static FM1_AUDIO_CODE void acid_render(unsigned frames)
{
    const uint8_t *p = cj.param[CJ_ACID];
    float cutoff = 22.0f + p01(p[0]) * 98.0f + acid_cut_add;
    float k = clampf(p01(p[1]) * 4.15f + acid_res_add, 0.0f, 4.2f);
    float envmod = p01(p[2]) * 64.0f + acid_env_add;
    float fdec = decay_coef(knob_time(p[3], 0.03f, 2.5f));
    unsigned wave = p[4];
    float morph = (float)wave * 0.25f;
    float tune = (float)p[5] - 12.0f;
    float glide = 1.0f - decay_coef(knob_time(p[6], 0.008f, 0.35f) * 0.35f);
    float accent_amt = p01(p[7]);
    float drive = 1.0f + p01(p[8]) * p01(p[8]) * 30.0f;
    unsigned drive_type = p[9];
    float sub = p01(p[10]) * 0.8f;
    float level = p01(p[11]);
    float adec = p[12] >= 127 ? 1.0f : decay_coef(knob_time(p[12], 0.08f, 6.0f));
    float arel = decay_coef(knob_time(p[13], 0.003f, 0.4f));
    float accdec = decay_coef(knob_time(p[14], 0.05f, 0.9f));
    float keytrack = p01(p[15]);
    float lfo_hz = (float)cj.tempo * (1.0f / 60.0f) / sync_beats[p[16] & 7U];
    float depth = p01(p[17]);
    unsigned shape = p[18], target = p[19];
    float makeup = 1.0f + k * 0.45f;
    float drive_comp = 1.0f / (drive_type == 1 ? 1.0f + (drive - 1.0f) * 0.15f : 1.0f + (drive - 1.0f) * 0.05f);

    for (unsigned n = 0; n < frames; ++n) {
        float previous = acid_lfo;
        acid_lfo += lfo_hz * INV_SR;
        if (acid_lfo >= 1.0f) acid_lfo -= 1.0f;
        lfo_value = lfo_shape(acid_lfo, shape, &acid_hold, previous) * depth;

        if (acid.sliding) acid.pitch += (acid.target - acid.pitch) * glide;
        else acid.pitch = acid.target;
        float pitch = acid.pitch + tune + pitch_add + (target == 2 ? lfo_value * 12.0f : 0.0f);
        float hz = mtof(pitch), dt = hz * INV_SR;
        acid.phase += dt;
        if (acid.phase >= 1.0f) acid.phase -= 1.0f;
        acid.sub += dt * 0.5f;
        if (acid.sub >= 1.0f) acid.sub -= 1.0f;
        float osc = saw(acid.phase, dt) * (1.0f - morph) + square(acid.phase, dt) * morph;
        osc += (acid.sub < 0.5f ? sub : -sub);

        /* Envelopes: filter decays always; amp holds while the gate is open. */
        acid.fenv *= fdec;
        acid.acc *= accdec;
        if (!acid.gate) acid.aenv *= arel;
        else if (acid.astage == 0) {
            acid.aenv += (1.02f - acid.aenv) * 0.06f;   /* ~0.4 ms attack */
            if (acid.aenv >= 1.0f) { acid.aenv = 1.0f; acid.astage = 1; }
        } else acid.aenv *= adec;

        float acc = acid.acc * accent_amt;
        float c = cutoff + acid.fenv * envmod * (1.0f + acc * 0.5f) + acc * 22.0f +
                  (acid.pitch - 48.0f) * keytrack + (target == 0 ? lfo_value * 36.0f : 0.0f);
        float g = prewarp(mtof(clampf(c, 10.0f, 132.0f)));
        float kk = clampf(k + (target == 1 ? lfo_value * 2.0f : 0.0f), 0.0f, 4.3f);
        float G = g / (1.0f + g), b = 1.0f - G;
        /* Zero-delay-feedback 4-pole ladder with a saturating input stage. */
        float S = G * G * G * b * acid.s[0] + G * G * b * acid.s[1] + G * b * acid.s[2] + b * acid.s[3];
        float G4 = G * G * G * G;
        /* A gentle high-pass in the feedback keeps the bass when resonant. */
        float u = soft((osc * makeup - kk * S) / (1.0f + kk * G4));
        float y = u;
        for (unsigned i = 0; i < 4; ++i) {
            float v = (y - acid.s[i]) * G;
            float out = v + acid.s[i];
            acid.s[i] = out + v;
            y = out;
        }
        float amp = acid.aenv * (1.0f + acc * 0.9f) * (target == 3 ? 1.0f - (lfo_value * 0.5f + 0.5f * depth) : 1.0f);
        float x = y * amp * drive;
        switch (drive_type) {
        case 1: x = clampf(x * 1.5f + 0.15f, -1.0f, 1.0f) - 0.15f; break;         /* fuzz */
        case 2: x = fsin(x * 0.25f + 0.25f) ; break;                                /* fold */
        case 3: x = soft(x) + 0.3f * soft(x * 4.0f) * (x > 0.0f ? 1.0f : 0.4f); break; /* bite */
        default: x = soft(x); break;
        }
        x *= drive_comp * level * 0.8f;
        /* DC blocker */
        acid.hp += (x - acid.hp) * 0.0015f;
        x -= acid.hp;
        out_l[n] += x;
        out_r[n] += x;
    }
}

/* ================================================================ poly */
enum { VOICES = 4 };
struct voice {
    float pitch, target, vel;
    float env, fenv, lpg;
    float ph[6];
    float s1l, s2l, s1r, s2r, lp;
    float age_vib, dt[6];
    uint32_t age;
    int8_t note;
    uint8_t gate, stage, active;
    /* string */
    float delay_len, last, bow_env, damp;
};
static struct voice voice[VOICES];
static uint32_t voice_clock;
enum { KS_LEN = 1024 };
static float ks_line[VOICES][KS_LEN];
static uint16_t ks_write[VOICES];
static float ks_burst[KS_LEN];

static FM1_AUDIO_CODE struct voice *voice_alloc(int note, unsigned limit, unsigned *index)
{
    unsigned best = 0;
    uint32_t oldest = 0xffffffffU;
    for (unsigned i = 0; i < limit; ++i)
        if (voice[i].note == note && voice[i].active) { *index = i; return &voice[i]; }
    for (unsigned pass = 0; pass < 2; ++pass)
        for (unsigned i = 0; i < limit; ++i) {
            /* Prefer silent voices, then released ones, then the oldest. */
            unsigned eligible = pass == 0 ? !voice[i].active : 1;
            uint32_t age = voice[i].age + (voice[i].gate ? 0x40000000U : 0U);
            if (eligible && (pass == 1 || !voice[i].active) && age <= oldest) { oldest = age; best = i; }
        }
    *index = best;
    return &voice[best];
}
static FM1_AUDIO_CODE unsigned voice_limit(void)
{
    if (cur_engine == CJ_NEON) return 1U + (cj.param[CJ_NEON][9] & 3U);
    return VOICES;
}
static FM1_AUDIO_CODE void poly_on(int note, float velocity, unsigned legato)
{
    unsigned index, limit = voice_limit();
    struct voice *v;
    /* Mono NEON or a sequencer slide glides the single active voice. */
    if (limit == 1 || legato) {
        unsigned found = VOICES;
        for (unsigned i = 0; i < limit; ++i) if (voice[i].gate) { found = i; break; }
        if (found < VOICES) {
            v = &voice[found];
            v->note = (int8_t)note; v->target = (float)note; v->vel = velocity;
            v->age = ++voice_clock;
            return;
        }
    }
    v = voice_alloc(note, limit, &index);
    float glide_from = v->active ? v->pitch : (float)note;
    memset(v->ph, 0, sizeof v->ph);
    for (unsigned i = 0; i < 6; ++i) v->ph[i] = (float)((noise_state >> (i * 4)) & 15U) * (1.0f / 16.0f);
    v->note = (int8_t)note;
    v->target = (float)note;
    v->pitch = cj.param[CJ_NEON][8] && cur_engine == CJ_NEON ? glide_from : (float)note;
    if (cur_engine == CJ_FOLD && cj.param[CJ_FOLD][8]) v->pitch = glide_from;
    v->vel = velocity;
    if (!v->active) v->env = 0.0f;
    v->gate = 1; v->active = 1; v->stage = 0;
    v->age = ++voice_clock;
    v->fenv = 1.0f;
    v->age_vib = 0.0f;
    if (cur_engine == CJ_FOLD) v->lpg = 1.0f;
    if (cur_engine == CJ_STRING) {
        const uint8_t *p = cj.param[CJ_STRING];
        float pitch = (float)note + 12.0f * (float)((int)p[5] - 2);
        float hz = mtof(pitch);
        float len = SR / hz;
        if (len > KS_LEN - 4) len = KS_LEN - 4;
        if (len < 2.0f) len = 2.0f;
        v->delay_len = len;
        v->damp = 0.0f;
        /* Excite: filtered noise burst with a pick-position comb. */
        unsigned n = (unsigned)len;
        unsigned pick = 1U + (unsigned)(p01(p[2]) * 0.5f * (float)n);
        float bright = 0.15f + p01(p[1]) * 0.85f, lp = 0.0f;
        float *line = ks_line[index];
        float *burst = ks_burst;
        for (unsigned i = 0; i < n; ++i) { lp += (noise() - lp) * bright; burst[i] = lp; }
        unsigned w = ks_write[index];
        for (unsigned i = 0; i < n; ++i) {
            float x = burst[i] - burst[(i + pick) % n];
            line[(w + KS_LEN - n + i) % KS_LEN] = x * velocity * 0.9f;
        }
        v->last = 0.0f;
        v->bow_env = 0.0f;
        v->env = 0.1f;
    }
}
static FM1_AUDIO_CODE void poly_off(int note)
{
    for (unsigned i = 0; i < VOICES; ++i)
        if (voice[i].note == note && voice[i].gate) voice[i].gate = 0;
}

/* ---------------------------------------------------------------- NEON */
static const float neon_detune[5] FM1_AUDIO_DATA = {-1.0f, -0.42f, 0.0f, 0.38f, 0.93f};
static const float neon_pan[5] FM1_AUDIO_DATA = {-1.0f, 0.6f, 0.0f, -0.6f, 1.0f};
static FM1_AUDIO_CODE void neon_render(unsigned frames)
{
    const uint8_t *p = cj.param[CJ_NEON];
    float detune = p01(p[0]) * p01(p[0]) * 0.9f;
    float spread = p01(p[1]);
    float sub = p01(p[2]) * 0.7f;
    float octave = 12.0f * (float)((int)p[3] - 2);
    float cutoff = 20.0f + p01(p[4]) * 108.0f;
    float res = p01(p[5]) * 0.97f;
    float envamt = p01(p[6]) * 60.0f;
    float keytrk = p01(p[7]);
    float glide = p[8] ? 1.0f - decay_coef(knob_time(p[8], 0.01f, 1.5f) * 0.3f) : 1.0f;
    float noise_lvl = p01(p[10]) * 0.4f;
    float level = p01(p[11]) * 0.85f;
    float att = knob_time(p[12], 0.002f, 4.0f);
    float atk = 1.0f - decay_coef(att * 0.35f);
    float dec = decay_coef(knob_time(p[13], 0.02f, 4.0f));
    float sus = p01(p[14]);
    float rel = decay_coef(knob_time(p[15], 0.01f, 6.0f));
    float lfo_hz = knob_time(p[16], 0.05f, 12.0f);
    float vib = p01(p[17]) * p01(p[17]) * 0.8f;
    float lfo_filter = p01(p[18]) * 30.0f;
    float pulse = p01(p[19]);
    float k = 2.0f - 2.0f * res;
    float gl = 0.7071f * (1.0f - spread * 0.5f), gr = gl;

    for (unsigned n = 0; n < frames; ++n) {
        lfo_phase += lfo_hz * INV_SR;
        if (lfo_phase >= 1.0f) lfo_phase -= 1.0f;
        float lfo = fsin(lfo_phase);
        float L = 0.0f, R = 0.0f;
        unsigned filter_update = (n & 7U) == 0;
        for (unsigned i = 0; i < VOICES; ++i) {
            struct voice *v = &voice[i];
            if (!v->active) continue;
            /* ADSR */
            if (v->gate) {
                if (v->stage == 0) { v->env += (1.25f - v->env) * atk; if (v->env >= 1.0f) { v->env = 1.0f; v->stage = 1; } }
                else v->env = sus + (v->env - sus) * dec;
            } else {
                v->env *= rel;
                if (v->env < 0.0002f) { v->active = 0; continue; }
            }
            v->fenv *= dec;
            v->pitch += (v->target - v->pitch) * glide;
            if (filter_update) {
                float base = v->pitch + octave + lfo * vib;
                for (unsigned s = 0; s < 5; ++s) v->dt[s] = mtof(base + neon_detune[s] * detune) * INV_SR;
                v->dt[5] = mtof(base - 12.0f) * INV_SR;
            }
            float side_l = 0.0f, side_r = 0.0f;
            for (unsigned s = 0; s < 5; ++s) {
                float dt = v->dt[s];
                v->ph[s] += dt;
                if (v->ph[s] >= 1.0f) v->ph[s] -= 1.0f;
                float x = saw(v->ph[s], dt);
                if (pulse > 0.0f) x = x * (1.0f - pulse) + pulse * square(v->ph[s], dt);
                float pan = neon_pan[s] * spread;
                side_l += x * (1.0f - pan);
                side_r += x * (1.0f + pan);
            }
            float dts = v->dt[5];
            v->ph[5] += dts;
            if (v->ph[5] >= 1.0f) v->ph[5] -= 1.0f;
            float s = square(v->ph[5], dts) * sub + noise() * noise_lvl;
            side_l = side_l * 0.3f + s;
            side_r = side_r * 0.3f + s;
            if (filter_update) {
                float c = cutoff + v->fenv * envamt * v->vel + (v->pitch - 60.0f) * keytrk + lfo * lfo_filter;
                v->lp = prewarp(mtof(clampf(c, 8.0f, 130.0f)));
            }
            float g = v->lp;
            float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            /* Simper SVF low-pass per side. */
            float v3 = side_l - v->s2l;
            float v1 = a1 * v->s1l + a2 * v3;
            float v2 = v->s2l + a2 * v->s1l + a3 * v3;
            v->s1l = 2.0f * v1 - v->s1l; v->s2l = 2.0f * v2 - v->s2l;
            float yl = v2;
            v3 = side_r - v->s2r;
            v1 = a1 * v->s1r + a2 * v3;
            v2 = v->s2r + a2 * v->s1r + a3 * v3;
            v->s1r = 2.0f * v1 - v->s1r; v->s2r = 2.0f * v2 - v->s2r;
            float amp = v->env * (0.5f + 0.5f * v->vel);
            L += yl * amp;
            R += v2 * amp;
        }
        out_l[n] += soft(L * level * gl * 1.4f);
        out_r[n] += soft(R * level * gr * 1.4f);
    }
}

/* ---------------------------------------------------------------- FOLD */
static const float fold_ratio[9] FM1_AUDIO_DATA = {0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 3.5f, 4.0f, 5.0f, 7.0f};
static FM1_AUDIO_CODE void fold_render(unsigned frames)
{
    const uint8_t *p = cj.param[CJ_FOLD];
    float fold = p01(p[0]) * 6.0f;
    float symm = (p01(p[1]) - 0.5f) * 1.2f;
    float ratio = fold_ratio[p[2] < 9 ? p[2] : 1];
    float fm = p01(p[3]) * p01(p[3]) * 3.0f;
    float lpg_dec = decay_coef(knob_time(p[4], 0.03f, 3.0f));
    float color = p01(p[5]);
    float lpg_rel = decay_coef(knob_time(p[6], 0.01f, 2.0f));
    float octave = 12.0f * (float)((int)p[7] - 2);
    float glide = p[8] ? 1.0f - decay_coef(knob_time(p[8], 0.01f, 1.0f) * 0.3f) : 1.0f;
    float drift = p01(p[9]) * 0.25f;
    float noise_lvl = p01(p[10]) * 0.5f;
    float level = p01(p[11]) * 1.4f;
    float atk = 1.0f - decay_coef(knob_time(p[12], 0.0005f, 1.0f) * 0.35f);
    float fdec = decay_coef(knob_time(p[13], 0.01f, 3.0f));
    float fenv_amt = p01(p[14]) * 6.0f;
    unsigned loop = p[15];
    float lfo_hz = knob_time(p[16], 0.05f, 20.0f);
    float lfo_fold = p01(p[17]) * 4.0f;
    float lfo_pitch = p01(p[18]) * p01(p[18]) * 12.0f;
    float random = p01(p[19]);

    for (unsigned n = 0; n < frames; ++n) {
        float previous = lfo_phase;
        lfo_phase += lfo_hz * INV_SR;
        if (lfo_phase >= 1.0f) lfo_phase -= 1.0f;
        float lfo = fsin(lfo_phase);
        if (lfo_phase < previous) lfo_hold = noise();
        lfo = lfo * (1.0f - random) + lfo_hold * random;
        drift_phase += 0.37f * INV_SR;
        if (drift_phase >= 1.0f) drift_phase -= 1.0f;
        float d = fsin(drift_phase) * drift;
        float out = 0.0f;
        for (unsigned i = 0; i < VOICES; ++i) {
            struct voice *v = &voice[i];
            if (!v->active) continue;
            if (v->gate) {
                if (v->stage == 0) { v->env += (1.05f - v->env) * atk; if (v->env >= 1.0f) { v->env = 1.0f; v->stage = 1; } }
                else { v->env *= fdec; if (loop && v->env < 0.05f) v->stage = 0; }
                v->lpg *= lpg_dec;
                if (v->lpg < 0.6f && loop) v->lpg = 1.0f;
            } else {
                v->env *= fdec;
                v->lpg *= lpg_rel;
                if (v->lpg < 0.0005f) { v->active = 0; continue; }
            }
            v->pitch += (v->target - v->pitch) * glide;
            float hz = mtof(v->pitch + octave + d + lfo * lfo_pitch);
            float dt = hz * INV_SR;
            v->ph[1] += dt * ratio;
            if (v->ph[1] >= 1.0f) v->ph[1] -= (float)ifloor(v->ph[1]);
            float mod = fsin(v->ph[1]);
            v->ph[0] += dt;
            if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
            float x = fsin(v->ph[0] + mod * fm * (0.4f + v->env * 0.6f));
            /* Wavefolder: gain into a triangle fold, smoothed into sines. */
            float gain = 1.0f + fold + v->env * fenv_amt + lfo * lfo_fold;
            float u = x * gain + symm + noise() * noise_lvl;
            float folded = fsin(u * 0.25f);
            /* Low pass gate: vactrol-ish, filter and VCA from one control. */
            float lev = v->lpg * v->vel;
            float cut = prewarp(40.0f * fexp2(lev * (4.0f + color * 8.0f)));
            float G = cut / (1.0f + cut);
            v->lp += (folded - v->lp) * G * 2.0f;
            float vca = color * lev + (1.0f - color);
            out += v->lp * vca * (0.3f + 0.7f * lev);
        }
        float y = soft(out * level);
        out_l[n] += y;
        out_r[n] += y;
    }
}

/* -------------------------------------------------------------- STRING */
static float body_s1, body_s2;
static FM1_AUDIO_CODE void string_render(unsigned frames)
{
    const uint8_t *p = cj.param[CJ_STRING];
    float decay = 0.985f + p01(p[0]) * 0.0148f;
    float bright = 0.2f + p01(p[1]) * 0.8f;
    float body = p01(p[3]);
    float damp_rate = 0.0005f + p01(p[4]) * 0.01f;
    float stereo = p01(p[6]);
    float level = p01(p[7]) * 0.7f;
    float bow = p01(p[12]);
    float bow_atk = 1.0f - decay_coef(knob_time(p[13], 0.005f, 2.0f) * 0.35f);
    float bow_rel = decay_coef(knob_time(p[14], 0.01f, 2.0f));
    float bow_color = 0.05f + p01(p[15]) * 0.9f;
    float vib_hz = knob_time(p[16], 0.5f, 9.0f);
    float vib = p01(p[17]) * p01(p[17]) * 0.03f;
    float vib_delay = decay_coef(knob_time(p[18], 0.01f, 2.0f));
    float trem = p01(p[19]) * 0.8f;
    float bg = prewarp(220.0f), bk = 1.2f;
    float ba1 = 1.0f / (1.0f + bg * (bg + bk)), ba2 = bg * ba1, ba3 = bg * ba2;

    for (unsigned n = 0; n < frames; ++n) {
        lfo_phase += vib_hz * INV_SR;
        if (lfo_phase >= 1.0f) lfo_phase -= 1.0f;
        float lfo = fsin(lfo_phase);
        float L = 0.0f, R = 0.0f;
        for (unsigned i = 0; i < VOICES; ++i) {
            struct voice *v = &voice[i];
            if (!v->active) continue;
            float *line = ks_line[i];
            unsigned w = ks_write[i];
            v->age_vib = v->gate ? 1.0f - (1.0f - v->age_vib) * vib_delay : v->age_vib;
            float len = v->delay_len * (1.0f - lfo * vib * v->age_vib);
            int li = (int)len;
            float frac = len - (float)li;
            float a = line[(w + KS_LEN - (unsigned)li) % KS_LEN];
            float b = line[(w + KS_LEN - (unsigned)li - 1U) % KS_LEN];
            float x = a + (b - a) * frac;
            /* Loop filter: one-pole low-pass sets brightness of the decay. */
            v->last += (x - v->last) * bright;
            float fb = v->last * (v->gate ? decay : decay * (1.0f - v->damp));
            if (!v->gate && v->damp < 0.5f) v->damp += damp_rate;
            /* Bow: continuous filtered noise while held. */
            v->bow_env = v->gate ? v->bow_env + (1.0f - v->bow_env) * bow_atk : v->bow_env * bow_rel;
            if (bow > 0.0f) {
                v->lp += (noise() - v->lp) * bow_color;
                fb += v->lp * bow * v->bow_env * 0.05f;
            }
            line[w] = clampf(fb, -2.0f, 2.0f);
            ks_write[i] = (uint16_t)((w + 1U) % KS_LEN);
            float amp = 1.0f - trem * (0.5f + 0.5f * lfo);
            float pan = ((float)i - 1.5f) * 0.5f * stereo;
            L += x * amp * (1.0f - pan);
            R += x * amp * (1.0f + pan);
            v->env = v->env * 0.999f + (x < 0.0f ? -x : x) * 0.001f;
            if (!v->gate && v->env < 0.0003f && v->bow_env < 0.001f) v->active = 0;
        }
        float mono = (L + R) * 0.5f;
        float v3 = mono - body_s2;
        float v1 = ba1 * body_s1 + ba2 * v3;
        float v2 = body_s2 + ba2 * body_s1 + ba3 * v3;
        body_s1 = 2.0f * v1 - body_s1; body_s2 = 2.0f * v2 - body_s2;
        float bp = v1 * body * 1.5f;
        out_l[n] += soft((L + bp) * level);
        out_r[n] += soft((R + bp) * level);
    }
}

/* ------------------------------------------------------------ dispatch */
static FM1_AUDIO_CODE void synth_on(int note, float velocity, unsigned legato)
{
    note += (int)pitch_add;
    poly_on(note < 0 ? 0 : note > 127 ? 127 : note, velocity, legato);
}
static FM1_AUDIO_CODE void synth_render(unsigned frames)
{
    switch (cur_engine) {
    case CJ_FOLD: fold_render(frames); break;
    case CJ_STRING: string_render(frames); break;
    default: neon_render(frames); break;
    }
}
static FM1_AUDIO_CODE void voices_release(void)
{
    acid.count = 0; acid.gate = 0;
    for (unsigned i = 0; i < VOICES; ++i) voice[i].gate = 0;
}

/* =============================================================== DRUMS */
struct drum {
    float env, penv, ph, ph2, s1, s2, hp, vel, note, tail;
    uint32_t t;
    uint8_t on;
};
static struct drum drums[CJ_DRUMS];
static float metal_ph[6], metal_hp1, metal_hp2, metal_hp3;
static float drum_decay_mul = 1.0f, roll_pitch;
static const float metal_ratio[6] FM1_AUDIO_DATA = {1.0f, 1.4826f, 1.8007f, 2.5456f, 2.7272f, 3.8504f};

static FM1_AUDIO_CODE void drum_trigger(unsigned t, float velocity, int note)
{
    struct drum *d = &drums[t];
    d->on = 1; d->env = 1.0f; d->penv = 1.0f; d->vel = velocity; d->t = 0;
    d->note = (float)note;
    d->tail = 1.0f;
    if (t == T_KICK) d->ph = 0.0f;
    if (t == T_HAT) drums[T_OHAT].tail = 0.0f;     /* closed hat chokes the open one */
}

/* Per-block coefficients, then one shared per-sample loop. */
static FM1_AUDIO_CODE void drums_render(float *mono, float *left, float *right, float *send, const float *gain, unsigned frames)
{
    float dec[CJ_DRUMS], tune[CJ_DRUMS], tone[CJ_DRUMS], drive[CJ_DRUMS], sendg[CJ_DRUMS];
    for (unsigned t = 0; t < CJ_DRUMS; ++t) {
        const uint8_t *p = cj.drum[t];
        tune[t] = ((float)p[0] - 64.0f) * (1.0f / 64.0f);
        tone[t] = p01(p[2]);
        drive[t] = 1.0f + p01(p[3]) * p01(p[3]) * 12.0f;
        sendg[t] = p01(cj.send[t]) * gain[t];
    }
    static const float lo[CJ_DRUMS] FM1_AUDIO_DATA = {0.08f, 0.05f, 0.012f, 0.08f, 0.02f, 0.25f};
    static const float hi[CJ_DRUMS] FM1_AUDIO_DATA = {1.4f, 0.6f, 0.18f, 1.2f, 0.6f, 2.5f};
    for (unsigned t = 0; t < CJ_DRUMS; ++t)
        dec[t] = decay_coef(knob_time(cj.drum[t][1], lo[t], hi[t]) * drum_decay_mul);
    float kick_f = 50.0f * fexp2(tune[T_KICK]), kick_sweep = 2.0f + tone[T_KICK] * 8.0f;
    float pdec = decay_coef(0.012f + tone[T_KICK] * 0.03f);
    float clap_g = prewarp(900.0f * fexp2(tune[T_CLAP] + roll_pitch * 1.5f)), clap_k = 1.6f - tone[T_CLAP] * 1.2f;
    float ca1 = 1.0f / (1.0f + clap_g * (clap_g + clap_k)), ca2 = clap_g * ca1, ca3 = clap_g * ca2;
    float metal_f = 330.0f * fexp2(tune[T_HAT] * 0.7f);
    float hat_hp = 0.55f + tone[T_HAT] * 0.4f;
    float ride_f = 420.0f * fexp2(tune[T_RIDE] * 0.7f);
    float perc_dec_pitch = decay_coef(0.02f);
    float burst = decay_coef(0.004f);
    unsigned metal_on = drums[T_HAT].on || drums[T_OHAT].on;

    for (unsigned n = 0; n < frames; ++n) {
        float m = 0.0f, l = 0.0f, r = 0.0f, s = 0.0f, x;
        struct drum *d;
        /* KICK: sine with a fast pitch sweep and a click. */
        d = &drums[T_KICK];
        if (d->on) {
            d->penv *= pdec;
            d->ph += kick_f * (1.0f + kick_sweep * d->penv) * INV_SR;
            if (d->ph >= 1.0f) d->ph -= 1.0f;
            x = fsin(d->ph) * d->env + noise() * d->penv * d->penv * 0.25f * tone[T_KICK];
            x = soft(x * drive[T_KICK]) * d->vel;
            d->env *= dec[T_KICK];
            if (d->env < 0.0005f) d->on = 0;
            m += x * gain[T_KICK]; s += x * sendg[T_KICK];
        }
        /* CLAP: band-passed noise, three quick bursts then a tail. */
        d = &drums[T_CLAP];
        if (d->on) {
            float n0 = noise();
            float v3 = n0 - d->s2, v1 = ca1 * d->s1 + ca2 * v3, v2 = d->s2 + ca2 * d->s1 + ca3 * v3;
            d->s1 = 2.0f * v1 - d->s1; d->s2 = 2.0f * v2 - d->s2;
            if (d->t < 1323U && d->t % 441U == 0) d->penv = 1.0f;
            d->penv *= burst;
            float a = d->t < 1323U ? d->penv : d->env;
            if (d->t >= 1323U) d->env *= dec[T_CLAP];
            ++d->t;
            x = soft(v1 * 2.2f * drive[T_CLAP]) * a * d->vel;
            if (d->t > 1323U && d->env < 0.0005f) d->on = 0;
            m += x * gain[T_CLAP]; s += x * sendg[T_CLAP];
        }
        /* HATS share one metallic source: six detuned squares plus noise. */
        if (metal_on) {
            float src = 0.0f;
            for (unsigned i = 0; i < 6U; ++i) {
                metal_ph[i] += metal_f * metal_ratio[i] * INV_SR;
                if (metal_ph[i] >= 1.0f) metal_ph[i] -= 1.0f;
                src += metal_ph[i] < 0.5f ? 1.0f : -1.0f;
            }
            src = src * 0.12f + noise() * 0.35f;
            /* Two one-pole high-passes. */
            metal_hp1 += (src - metal_hp1) * (1.0f - hat_hp);
            float h1 = src - metal_hp1;
            metal_hp2 += (h1 - metal_hp2) * (1.0f - hat_hp);
            float h = h1 - metal_hp2;
            d = &drums[T_HAT];
            if (d->on) {
                x = h * d->env * d->vel * drive[T_HAT];
                d->env *= dec[T_HAT];
                if (d->env < 0.0005f) d->on = 0;
                l += x * gain[T_HAT] * 0.8f; r += x * gain[T_HAT]; s += x * sendg[T_HAT];
            }
            d = &drums[T_OHAT];
            if (d->on) {
                if (d->tail < 1.0f) d->env *= 0.995f;                         /* choked */
                x = h * d->env * d->vel * drive[T_OHAT] * 0.9f;
                d->env *= dec[T_OHAT];
                if (d->env < 0.0005f) d->on = 0;
                l += x * gain[T_OHAT]; r += x * gain[T_OHAT] * 0.8f; s += x * sendg[T_OHAT];
            }
        }
        /* PERC: two-operator FM blip, pitched by the step note. */
        d = &drums[T_PERC];
        if (d->on) {
            float f = 180.0f * fexp2(tune[T_PERC] * 1.5f + d->note * (1.0f / 12.0f)) * (1.0f + d->penv * 0.5f);
            d->penv *= perc_dec_pitch;
            d->ph2 += f * 1.47f * INV_SR; if (d->ph2 >= 1.0f) d->ph2 -= 1.0f;
            d->ph += f * INV_SR; if (d->ph >= 1.0f) d->ph -= 1.0f;
            x = fsin(d->ph + fsin(d->ph2) * tone[T_PERC] * 1.5f * d->env) * d->env * d->vel;
            x = soft(x * drive[T_PERC]);
            d->env *= dec[T_PERC];
            if (d->env < 0.0005f) d->on = 0;
            l += x * gain[T_PERC] * 0.75f; r += x * gain[T_PERC]; s += x * sendg[T_PERC];
        }
        /* RIDE: metallic squares at a higher ratio set, band-limited. */
        d = &drums[T_RIDE];
        if (d->on) {
            float src = 0.0f;
            for (unsigned i = 0; i < 3U; ++i) {
                float ph = d->ph * metal_ratio[i * 2U];
                src += (ph - (float)ifloor(ph)) < 0.5f ? 1.0f : -1.0f;
            }
            d->ph += ride_f * INV_SR;
            if (d->ph >= 64.0f) d->ph -= 64.0f;
            src = src * 0.2f + noise() * 0.3f;
            metal_hp3 += (src - metal_hp3) * (0.4f - tone[T_RIDE] * 0.3f);
            x = (src - metal_hp3) * d->env * d->vel * 0.6f;
            d->env *= dec[T_RIDE];
            if (d->env < 0.0005f) d->on = 0;
            l += x * gain[T_RIDE]; r += x * gain[T_RIDE] * 0.7f; s += x * sendg[T_RIDE];
        }
        mono[n] = m; left[n] = l; right[n] = r; send[n] = s;
    }
}

/* =========================================================== SEQUENCER */
static struct {
    uint32_t remaining, duration;
    uint8_t started;
} clk;
static struct { uint32_t left, interval, count; float vel; } ratchet[CJ_DRUMS];
static int acid_note = -1;
static int8_t chord_notes[4];
static uint8_t chord_count;
static uint32_t acid_gate_left, synth_gate_left;
static float density;
static uint8_t roll_zone;
static uint32_t noise_seq = 0x1234567U;
static const int8_t chords[5][4] FM1_AUDIO_DATA = {{0, 127, 0, 0}, {0, 3, 7, 127}, {0, 3, 7, 10}, {0, 5, 7, 127}, {0, 3, 7, 14}};

CJ_INLINE unsigned seq_chance(float p)
{
    noise_seq = noise_seq * 1664525U + 1013904223U;
    return (float)(noise_seq >> 8) * (1.0f / 16777216.0f) < p;
}
static float swing_amount;
CJ_INLINE uint32_t step_samples(unsigned step)
{
    float base = SR * 60.0f / ((float)cj.tempo * 4.0f);
    float swing = swing_amount * 0.01f * 0.66f;
    return (uint32_t)(base * ((step & 1U) ? 1.0f - swing : 1.0f + swing));
}
static FM1_AUDIO_CODE void synth_release(void)
{
    for (unsigned i = 0; i < chord_count; ++i) poly_off(chord_notes[i] + (int)pitch_add);
    chord_count = 0;
}
static FM1_AUDIO_CODE void acid_release(void)
{
    if (acid_note >= 0) acid_off(acid_note);
    acid_note = -1;
}
static FM1_AUDIO_CODE void seq_stop(void)
{
    acid_release();
    synth_release();
    cj.playing = 0;
    clk.started = 0;
    cj.fill = 0;
}
static FM1_AUDIO_CODE void hit_track(unsigned t, float velocity, int note)
{
    cj.hits |= (uint8_t)(1U << t);
    if (t < CJ_DRUMS) drum_trigger(t, velocity, note);
}
static FM1_AUDIO_CODE void seq_tick(void)
{
    if (!clk.started) { clk.started = 1; cj.tick = 0; }
    uint32_t tick = cj.tick;
    unsigned pos = tick & 15U;
    if (pos == 0) {
        if (cj.next_pattern != cj.pattern) cj.pattern = cj.next_pattern;
        cj.bars = tick >> 4;
        cj.fill = cj.evolve && (cj.bars & 7U) == 7U;
    }
    const struct cj_pattern *p = &cj.pat[cj.pattern % CJ_PATTERNS];
    cj.play_step = (uint8_t)pos;
    clk.duration = clk.remaining = step_samples(pos);
    for (unsigned t = 0; t < CJ_TRACKS; ++t) {
        unsigned len = p->length[t] ? p->length[t] : 16U;
        unsigned at = tick % len;
        const struct cj_step *s = &p->step[t][at];
        unsigned on = (s->flags & CJ_GATE) != 0, ratch = (s->flags & CJ_RATCHET) ? 2U : 1U;
        float velocity = (s->flags & CJ_ACCENT) ? 1.0f : 0.72f;
        if (t == T_HAT || t == T_OHAT || t == T_PERC || t == T_RIDE) {
            if (on && density < 0.0f && seq_chance(-density)) on = 0;
            if (!on && density > 0.0f && t != T_OHAT && seq_chance(density * 0.45f)) { on = 1; velocity = 0.45f; }
        }
        if (t == T_CLAP && roll_zone) {
            on = roll_zone > 1 || (pos & 1U) == 0;
            ratch = roll_zone > 2 ? roll_zone - 1U : 1U;
            velocity = 0.6f + roll_pitch * 0.4f;
        }
        if (cj.fill && pos >= 12U) {
            if (t == T_CLAP) { on = 1; ratch = pos >= 14U ? 4U : 2U; velocity = 0.55f + 0.1f * (float)(pos - 12U); }
            if (t == T_OHAT && pos == 14U) on = 1;
        }
        if (cj.mute & (1U << t)) on = 0;
        if (t < CJ_DRUMS) {
            if (!on) continue;
            hit_track(t, velocity, s->note);
            if (ratch > 1U) {
                ratchet[t].left = ratch - 1U;
                ratchet[t].interval = ratchet[t].count = clk.duration / ratch;
                ratchet[t].vel = velocity * 0.8f;
            }
        } else if (t == T_ACID) {
            const struct cj_step *before = &p->step[t][(at + len - 1U) % len];
            if (!on) { if (!acid_gate_left || (cj.mute & (1U << t))) acid_release(); continue; }
            int note = cj_track_root(T_ACID) + s->note;
            unsigned legato = (before->flags & CJ_GATE) && (before->flags & CJ_SLIDE) && acid_note >= 0;
            if (legato) {
                int old = acid_note;
                acid_note = note;
                acid_on(note, velocity > 0.9f ? 1.0f : 0.7f, 1);
                if (old != note) acid_off(old);
            } else {
                acid_release();
                acid_note = note;
                acid_on(note, velocity > 0.9f ? 1.0f : 0.7f, 0);
            }
            hit_track(t, velocity, note);
            acid_gate_left = (s->flags & CJ_SLIDE) ? 0 : 1U + (uint32_t)((float)clk.duration * (float)cj.gate * 0.01f);
        } else {
            if (!on) { if (cj.mute & (1U << t)) synth_release(); continue; }
            synth_release();
            int root = cj_track_root(T_SYNTH) + s->note;
            const int8_t *c = chords[cj.chord % 5U];
            for (unsigned i = 0; i < 4U && c[i] != 127 && chord_count < VOICES; ++i) {
                chord_notes[chord_count++] = (int8_t)(root + c[i]);
                synth_on(root + c[i], velocity, 0);
            }
            hit_track(t, velocity, root);
            synth_gate_left = (s->flags & CJ_SLIDE) ? clk.duration * 8U
                              : 1U + (uint32_t)((float)clk.duration * (float)cj.gate * 0.012f);
        }
    }
    cj.tick = tick + 1U;
}
CJ_INLINE void seq_sample(void)
{
    if (cj.playing) {
        if (clk.remaining <= 1U) seq_tick(); else --clk.remaining;
    }
    for (unsigned t = 0; t < CJ_DRUMS; ++t)
        if (ratchet[t].left && --ratchet[t].count == 0) {
            drum_trigger(t, ratchet[t].vel, drums[t].note > 0.0f ? (int)drums[t].note : 0);
            ratchet[t].vel *= 0.92f;
            ratchet[t].count = ratchet[t].interval;
            --ratchet[t].left;
        }
    if (acid_gate_left && --acid_gate_left == 0) acid_release();
    if (synth_gate_left && --synth_gate_left == 0) synth_release();
}

/* ============================================================== MASTER */
/* The delay line runs at half the sample rate (22.05 kHz): 0.37 s in half
 * the RAM. Repeats are low-passed anyway. */
enum { DELAY_LEN = 8192 };
static int16_t delay_l[DELAY_LEN], delay_r[DELAY_LEN];
static unsigned delay_pos;
static float delay_lp_l, delay_lp_r, delay_time, delay_prev_l, delay_prev_r;
static float crush_hold_l, crush_hold_r, crush_phase;
static const float delay_beats[8] FM1_AUDIO_DATA = {0.125f, 0.25f, 1.0f / 6.0f, 0.5f, 0.75f, 0.75f, 1.0f, 1.5f};
static float master_lp = 20000.0f, master_hp = 10.0f, crush_amt, throw_amt, drive_amt, kill_amt, riser_amt, gate_amt;
static float flp[4], fhp[4], rbp[2], gate_gain = 1.0f, track_gain[CJ_TRACKS];
static float bus_drum[FM1_BLOCK_FRAMES], bus_l[FM1_BLOCK_FRAMES], bus_r[FM1_BLOCK_FRAMES], bus_send[FM1_BLOCK_FRAMES];
static float bus_acid[FM1_BLOCK_FRAMES], bus_syl[FM1_BLOCK_FRAMES], bus_syr[FM1_BLOCK_FRAMES];

static FM1_AUDIO_CODE void macros_update(void)
{
    float lp = 20000.0f, hp = 10.0f, crush = p01(cj.fx[3]), swing = (float)cj.swing;
    float thr = 0.0f, dens = 0.0f, drv = 0.0f, kill = 0.0f, riser = 0.0f, gate = 0.0f, decay = 1.0f, pitch = 0.0f;
    unsigned roll = 0;
    float rp = 0.0f, acut = 0.0f, ares = 0.0f, aenv = 0.0f;
    for (unsigned m = 0; m < CJ_MACROS; ++m) {
        float v = p01(cj.macro[m]);
        switch (cj.macro_id[m]) {
        case M_FILTER:
            if (v < 0.47f) lp = 20000.0f * fexp2(-(0.47f - v) * 14.9f);
            if (v > 0.53f) hp = 20.0f * fexp2((v - 0.53f) * 15.5f);
            break;
        case M_HIPASS: { float h = 20.0f * fexp2(v * 6.6f); if (h > hp) hp = h; break; }
        case M_ROLL: roll = v < 0.1f ? 0U : v < 0.35f ? 1U : v < 0.6f ? 2U : v < 0.85f ? 3U : 4U; rp = v; break;
        case M_CRUSH: if (v > crush) crush = v; break;
        case M_THROW: thr = v; break;
        case M_ACIDM: acut = v * 40.0f; ares = v * 1.3f; aenv = v * 30.0f; break;
        case M_DENSITY: dens = (v - 0.5f) * 2.0f; break;
        case M_DRIVE: drv = v; break;
        case M_KILL: kill = v; break;
        case M_RISER: riser = v; break;
        case M_GATE: gate = v; break;
        case M_DECAY: decay = fexp2((v - 0.5f) * 2.5f); break;
        case M_PITCH: pitch = (float)ifloor((v - 0.5f) * 24.0f + 0.5f); break;
        default: swing = v * 50.0f; break;
        }
    }
    float kill_hp = 20.0f + kill * 160.0f;
    master_lp = lp; master_hp = hp > kill_hp ? hp : kill_hp;
    crush_amt = crush; throw_amt = thr; drive_amt = drv; kill_amt = kill; riser_amt = riser; gate_amt = gate;
    drum_decay_mul = decay; pitch_add = pitch + (float)ifloor(riser * riser * 12.0f);
    roll_zone = (uint8_t)roll; roll_pitch = rp; density = dens; swing_amount = swing;
    acid_cut_add = acut; acid_res_add = ares; acid_env_add = aenv;
    for (unsigned t = 0; t < CJ_TRACKS; ++t) {
        float target = (cj.mute & (1U << t)) ? 0.0f : p01(cj.level[t]);
        if (t == T_KICK || t == T_ACID) target *= 1.0f - kill;
        track_gain[t] += (target - track_gain[t]) * 0.25f;   /* per block: ~10 ms */
    }
}

CJ_INLINE void svf(float *s, float g, float k, float in, float *lp, float *bp)
{
    float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    float v3 = in - s[1], v1 = a1 * s[0] + a2 * v3, v2 = s[1] + a2 * s[0] + a3 * v3;
    s[0] = 2.0f * v1 - s[0]; s[1] = 2.0f * v2 - s[1];
    *lp = v2; *bp = v1;
}

static FM1_AUDIO_CODE void master_render(unsigned frames)
{
    /* Delay: mono send in, ping-pong out, at half rate. */
    float ret = p01(cj.fx[2]) * 1.4f;
    float fb = clampf(p01(cj.fx[1]) * 0.9f + throw_amt * 0.25f, 0.0f, 0.97f);
    float send_boost = 1.0f + throw_amt * 3.0f;
    unsigned ti = cj.fx[0] & 7U;
    float target = SR * 0.5f * 60.0f / (float)cj.tempo * delay_beats[ti];
    if (target > DELAY_LEN - 2) target = DELAY_LEN - 2;
    if (delay_time <= 0.0f) delay_time = target;
    for (unsigned n = 0; n + 1U < frames; n += 2U) {
        delay_time += (target - delay_time) * 0.001f;
        unsigned d = (unsigned)delay_time;
        unsigned r = (delay_pos + DELAY_LEN - d) & (DELAY_LEN - 1U);
        float wl = (float)delay_l[r] * (1.0f / 16384.0f), wr = (float)delay_r[r] * (1.0f / 16384.0f);
        delay_lp_l += (wl - delay_lp_l) * 0.6f;
        delay_lp_r += (wr - delay_lp_r) * 0.6f;
        float in = (bus_send[n] + bus_send[n + 1U]) * 0.5f * send_boost;
        delay_l[delay_pos] = (int16_t)(clampf(in + delay_lp_r * fb, -1.9f, 1.9f) * 16384.0f);
        delay_r[delay_pos] = (int16_t)(clampf(delay_lp_l * fb, -1.9f, 1.9f) * 16384.0f);
        delay_pos = (delay_pos + 1U) & (DELAY_LEN - 1U);
        out_l[n] += (delay_prev_l + wl) * 0.5f * ret;
        out_r[n] += (delay_prev_r + wr) * 0.5f * ret;
        out_l[n + 1U] += wl * ret;
        out_r[n + 1U] += wr * ret;
        delay_prev_l = wl; delay_prev_r = wr;
    }
    /* Riser, master filter, drive, crush. */
    float lpg = prewarp(master_lp), hpg = prewarp(master_hp);
    unsigned use_lp = master_lp < 19000.0f, use_hp = master_hp > 25.0f;
    float rg = prewarp(300.0f * fexp2(riser_amt * 5.0f)), rl = riser_amt * riser_amt * 0.6f;
    float drive = 1.0f + drive_amt * 5.0f, dcomp = 1.0f / (1.0f + drive_amt * 1.8f);
    for (unsigned n = 0; n < frames; ++n) {
        float l = out_l[n], r = out_r[n], lo, bp;
        if (rl > 0.0f) { svf(rbp, rg, 0.25f, noise(), &lo, &bp); l += bp * rl; r += bp * rl; }
        if (use_lp) { svf(flp, lpg, 1.0f, l, &l, &bp); svf(flp + 2, lpg, 1.0f, r, &r, &bp); }
        if (use_hp) {
            svf(fhp, hpg, 1.0f, l, &lo, &bp); l -= lo;
            svf(fhp + 2, hpg, 1.0f, r, &lo, &bp); r -= lo;
        }
        if (drive_amt > 0.0f) { l = soft(l * drive) * dcomp * 1.6f; r = soft(r * drive) * dcomp * 1.6f; }
        out_l[n] = l; out_r[n] = r;
    }
    if (crush_amt > 0.0f) {
        float rate = 1.0f - crush_amt * 0.94f, levels = fexp2(12.0f - crush_amt * 9.0f), inv = 1.0f / levels;
        for (unsigned n = 0; n < frames; ++n) {
            crush_phase += rate;
            if (crush_phase >= 1.0f) {
                crush_phase -= 1.0f;
                crush_hold_l = (float)ifloor(out_l[n] * levels + 0.5f) * inv;
                crush_hold_r = (float)ifloor(out_r[n] * levels + 0.5f) * inv;
            }
            out_l[n] = crush_hold_l; out_r[n] = crush_hold_r;
        }
    }
}

/* ------------------------------------------------------------ greeting */
/* 16 kHz IMA ADPCM, low nibble first. */
static const int16_t ima_step[89] FM1_AUDIO_DATA = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724,
    796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026,
    4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500,
    20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t ima_index[16] FM1_AUDIO_DATA = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};
static struct { int predictor, index; unsigned decoded; float pos, prev, cur; uint8_t active; } hello;

static FM1_AUDIO_CODE float hello_next(void)
{
    unsigned i = hello.decoded++;
    unsigned code = (cj_hello_adpcm[i >> 1] >> ((i & 1U) * 4U)) & 15U;
    int step = ima_step[hello.index], diff = step >> 3;
    if (code & 4U) diff += step;
    if (code & 2U) diff += step >> 1;
    if (code & 1U) diff += step >> 2;
    hello.predictor += (code & 8U) ? -diff : diff;
    if (hello.predictor > 32767) hello.predictor = 32767;
    if (hello.predictor < -32768) hello.predictor = -32768;
    hello.index += ima_index[code];
    if (hello.index < 0) hello.index = 0;
    if (hello.index > 88) hello.index = 88;
    return (float)hello.predictor * (0.9f / 32768.0f);
}
static FM1_AUDIO_CODE void hello_render(unsigned frames)
{
    const float step = (float)CJ_HELLO_RATE * INV_SR;
    for (unsigned n = 0; n < frames && hello.active; ++n) {
        while (hello.pos >= 1.0f) {
            if (hello.decoded + 1U >= CJ_HELLO_SAMPLES) { hello.active = 0; cj.greeting = 0; break; }
            hello.prev = hello.cur;
            hello.cur = hello_next();
            hello.pos -= 1.0f;
        }
        float x = hello.prev + (hello.cur - hello.prev) * hello.pos;
        out_l[n] += x; out_r[n] += x;
        hello.pos += step;
    }
}

/* --------------------------------------------------------- scope/meter */
enum { SCOPE = 256 };
static int8_t scope[SCOPE];
static unsigned scope_pos, scope_decim;

void cj_scope_read(int8_t *out, unsigned count)
{
    unsigned start = (scope_pos + SCOPE - count) % SCOPE;
    for (unsigned i = 0; i < count; ++i) out[i] = scope[(start + i) % SCOPE];
}
unsigned cj_step_phase(void)
{
    if (!clk.duration) return 0;
    return (unsigned)((clk.duration - clk.remaining) * 255U / clk.duration);
}

/* ------------------------------------------------------------- render */
static FM1_AUDIO_CODE void handle_events(void)
{
    for (unsigned q = 0; q < 2U; ++q)
    while (rings[q].read != rings[q].write) {
        unsigned r = rings[q].read;
        uint8_t type = rings[q].e[r].type, a = rings[q].e[r].a, b = rings[q].e[r].b;
        rings[q].read = (r + 1U) % EVENTS;
        switch (type) {
        /* Live notes: b bit 7 selects the SYNTH track, else ACID. */
        case CJ_EV_NOTE_ON:
            if (b & 0x80U) synth_on(a, (float)(b & 0x7fU) * (1.0f / 127.0f), 0);
            else acid_on(a, (b & 0x7fU) > 110U ? 1.0f : 0.7f, 0);
            break;
        case CJ_EV_NOTE_OFF:
            if (b & 0x80U) poly_off(a + (int)pitch_add); else acid_off(a);
            break;
        case CJ_EV_DRUM: if (a < CJ_DRUMS) hit_track(a, (float)b * (1.0f / 127.0f), 0); break;
        case CJ_EV_ALL_OFF: voices_release(); acid_note = -1; chord_count = 0; break;
        case CJ_EV_START: clk.started = 0; clk.remaining = 0; cj.playing = 1; break;
        case CJ_EV_STOP: seq_stop(); break;
        case CJ_EV_ENGINE:
            synth_release();
            for (unsigned i = 0; i < VOICES; ++i) voice[i].gate = voice[i].active = 0;
            cur_engine = a >= CJ_NEON && a < CJ_ENGINES ? a : CJ_NEON;
            break;
        case CJ_EV_HELLO:
            memset(&hello, 0, sizeof hello);
            hello.active = CJ_HELLO_SAMPLES > 2U; hello.pos = 1.0f;
            cj.greeting = hello.active;
            break;
        default: break;
        }
    }
}

FM1_AUDIO_CODE void cj_render(int32_t *output)
{
    if (!audio_on) {
        for (unsigned n = 0; n < FM1_BLOCK_WORDS; ++n) output[n] = 0;
        return;
    }
    handle_events();
    macros_update();
    /* 32-frame slices: sequencer events land within 0.7 ms. */
    for (unsigned base = 0; base < FM1_BLOCK_FRAMES; base += 32U) {
        for (unsigned n = 0; n < 32U; ++n) seq_sample();
        for (unsigned n = 0; n < 32U; ++n) out_l[n] = out_r[n] = 0.0f;
        acid_render(32U);
        for (unsigned n = 0; n < 32U; ++n) { bus_acid[base + n] = out_l[n]; out_l[n] = out_r[n] = 0.0f; }
        synth_render(32U);
        for (unsigned n = 0; n < 32U; ++n) { bus_syl[base + n] = out_l[n]; bus_syr[base + n] = out_r[n]; }
        drums_render(bus_drum + base, bus_l + base, bus_r + base, bus_send + base, track_gain, 32U);
    }
    /* Mix: synth through the trance gate, sends into the delay. */
    float ga = track_gain[T_ACID], gs = track_gain[T_SYNTH];
    float sa = p01(cj.send[T_ACID]) * ga, ss = p01(cj.send[T_SYNTH]) * gs;
    static const uint16_t gate_bits = 0xb6dbU;
    float gate_target = (gate_bits >> (cj.play_step & 15U)) & 1U ? 1.0f : 1.0f - gate_amt;
    if (!cj.playing) gate_target = 1.0f;
    for (unsigned n = 0; n < FM1_BLOCK_FRAMES; ++n) {
        gate_gain += (gate_target - gate_gain) * 0.02f;
        float syl = bus_syl[n] * gate_gain, syr = bus_syr[n] * gate_gain;
        out_l[n] = (bus_drum[n] + bus_l[n]) * 0.8f + bus_acid[n] * ga + syl * gs;
        out_r[n] = (bus_drum[n] + bus_r[n]) * 0.8f + bus_acid[n] * ga + syr * gs;
        bus_send[n] += bus_acid[n] * sa + (syl + syr) * 0.5f * ss;
    }
    master_render(FM1_BLOCK_FRAMES);
    hello_render(FM1_BLOCK_FRAMES);
    for (unsigned n = 0; n < FM1_BLOCK_FRAMES; ++n) {
        float l = soft(out_l[n] * 0.9f), r = soft(out_r[n] * 0.9f);
        output[2U * n] = (int32_t)(l * 8388000.0f);
        output[2U * n + 1U] = (int32_t)(r * 8388000.0f);
        if (++scope_decim >= 2U) {
            scope_decim = 0;
            scope[scope_pos] = (int8_t)clampf((l + r) * 80.0f, -127.0f, 127.0f);
            scope_pos = (scope_pos + 1U) % SCOPE;
        }
    }
}

void cj_dsp_init(void)
{
    memset(&acid, 0, sizeof acid);
    memset(voice, 0, sizeof voice);
    memset(ks_line, 0, sizeof ks_line);
    memset(delay_l, 0, sizeof delay_l);
    memset(delay_r, 0, sizeof delay_r);
    memset(drums, 0, sizeof drums);
    memset(ratchet, 0, sizeof ratchet);
    memset(&clk, 0, sizeof clk);
    memset(&hello, 0, sizeof hello);
    acid_note = -1; chord_count = 0; acid_gate_left = synth_gate_left = 0;
    acid.target = acid.pitch = 36.0f;
    cur_engine = cj.engine;
    for (unsigned t = 0; t < CJ_TRACKS; ++t) track_gain[t] = 0.0f;
    rings[0].read = rings[0].write;
    rings[1].read = rings[1].write;
}
