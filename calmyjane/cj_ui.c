/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave: Calmy Jane panel - an 8-track techno groovebox. Entry gesture,
 * greeting splash, perform view with eight coloured lanes and four macro
 * knobs, mute mode, track editing, presets and master FX. Control task only. */
#include "cj_int.h"
#define CJ_SMALL __attribute__((minsize))
#include <string.h>

/* Stock panel button order (see screen.c). */
enum { OCT_DOWN, OCT_UP, FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC };
#define BUTTON(b) (1U << (b))
enum { ENTRY_HOLD_MS = 1000U, SPLASH_MS = 2600U };

enum { BACK = 0x0000, PANEL = 0x18e3, TEXT = 0xef5d, ACCENT = 0x07ff, DIM = 0x738e,
       GREEN = 0x07e0, AMBER = 0xfd20, RED = 0xf800, PINK = 0xf81f, DEEP = 0x0841,
       PLAYHEAD = 0x0320, TRANSPARENT = 0x0821 };

enum { P_SPLASH, P_PLAY, P_EDIT, P_FX, P_PRESET };

static const uint8_t white_keys[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t black_keys[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};

static struct {
    uint8_t initialised, active, page, edit_page, fx_page, preset_cursor, track;
    uint8_t rec, keys_mode, accent_mode, mute_latched, mute_hold, mute_used, arp_long;
    int8_t octave;
    uint8_t last_step[CJ_TRACKS];
    int8_t note[CJ_TRACKS];
    uint8_t hit_show;
    uint32_t hit_at, arp_at, evolved_bar;
    uint32_t combo_since, combo_fired;
    uint32_t prev_buttons, prev_keys, ignore_buttons;
    uint8_t key_note[27];
    uint32_t splash_until, entered_at;
    const char *notice;
    uint32_t notice_until;
    /* painter */
    uint32_t band_hash[15];
    uint8_t band, frame_running;
    uint32_t frame_at;
    uint8_t led[41], led_valid;
} ui;
static uint8_t frame_hits;

/* ------------------------------------------------------------ painter */
enum { ROWS = 16, BANDS = FM1_SCREEN_HEIGHT / ROWS };
static uint16_t band_pixels[FM1_SCREEN_WIDTH * ROWS];
static unsigned band_top;
static int8_t frame_scope[224];
static uint32_t frame_now;

static const uint8_t font[36][5] = {
    {0x3e, 0x51, 0x49, 0x45, 0x3e}, {0, 0x42, 0x7f, 0x40, 0},       {0x42, 0x61, 0x51, 0x49, 0x46},
    {0x21, 0x41, 0x45, 0x4b, 0x31}, {0x18, 0x14, 0x12, 0x7f, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3c, 0x4a, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36},
    {0x06, 0x49, 0x49, 0x29, 0x1e}, {0x7e, 0x11, 0x11, 0x11, 0x7e}, {0x7f, 0x49, 0x49, 0x49, 0x36},
    {0x3e, 0x41, 0x41, 0x41, 0x22}, {0x7f, 0x41, 0x41, 0x22, 0x1c}, {0x7f, 0x49, 0x49, 0x49, 0x41},
    {0x7f, 0x09, 0x09, 0x09, 0x01}, {0x3e, 0x41, 0x49, 0x49, 0x7a}, {0x7f, 0x08, 0x08, 0x08, 0x7f},
    {0, 0x41, 0x7f, 0x41, 0},       {0x20, 0x40, 0x41, 0x3f, 0x01}, {0x7f, 0x08, 0x14, 0x22, 0x41},
    {0x7f, 0x40, 0x40, 0x40, 0x40}, {0x7f, 0x02, 0x0c, 0x02, 0x7f}, {0x7f, 0x04, 0x08, 0x10, 0x7f},
    {0x3e, 0x41, 0x41, 0x41, 0x3e}, {0x7f, 0x09, 0x09, 0x09, 0x06}, {0x3e, 0x41, 0x51, 0x21, 0x5e},
    {0x7f, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7f, 0x01, 0x01},
    {0x3f, 0x40, 0x40, 0x40, 0x3f}, {0x1f, 0x20, 0x40, 0x20, 0x1f}, {0x3f, 0x40, 0x38, 0x40, 0x3f},
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}};
static const uint8_t punctuation[][6] = {
    {'-', 8, 8, 8, 8, 8},          {'/', 0x60, 0x18, 6, 1, 0},     {'+', 8, 8, 0x3e, 8, 8},
    {'#', 0x14, 0x7f, 0x14, 0x7f, 0x14}, {'%', 0x63, 0x13, 8, 0x64, 0x63},
    {'>', 0x41, 0x22, 0x14, 8, 0}, {'<', 8, 0x14, 0x22, 0x41, 0}, {'?', 2, 1, 0x51, 9, 6},
    {'!', 0, 0, 0x5f, 0, 0},       {'&', 0x36, 0x49, 0x55, 0x22, 0x50}, {'.', 0, 0x60, 0x60, 0, 0},
    {':', 0, 0x36, 0x36, 0, 0},    {'=', 0x14, 0x14, 0x14, 0x14, 0x14}, {',', 0, 0x50, 0x30, 0, 0},
    {'*', 0x14, 8, 0x3e, 8, 0x14}, {'(', 0, 0x1c, 0x22, 0x41, 0}, {')', 0, 0x41, 0x22, 0x1c, 0},
    {'\'', 0, 5, 3, 0, 0},         {'_', 0x40, 0x40, 0x40, 0x40, 0x40},
    {1, 0x7f, 0x3e, 0x1c, 0x08, 0}, /* play triangle */
    {2, 0x1c, 0x3e, 0x3e, 0x3e, 0x1c}, /* record dot */
    {3, 0x10, 0x30, 0x7f, 0x02, 0x04}, /* note glyph */
};

CJ_SMALL static void fill(int x, int y, int w, int h, uint16_t color)
{
    if (w <= 0 || h <= 0) return;
    int top = (int)band_top, bottom = top + ROWS;
    if (y >= bottom || y + h <= top || x >= (int)FM1_SCREEN_WIDTH || x + w <= 0) return;
    int y0 = y < top ? top : y, y1 = y + h > bottom ? bottom : y + h;
    int x0 = x < 0 ? 0 : x, x1 = x + w > (int)FM1_SCREEN_WIDTH ? (int)FM1_SCREEN_WIDTH : x + w;
    for (int r = y0; r < y1; ++r) {
        uint16_t *p = band_pixels + (r - top) * (int)FM1_SCREEN_WIDTH + x0;
        for (int c = x0; c < x1; ++c) *p++ = color;
    }
}
CJ_SMALL static void pixel(int x, int y, uint16_t color) { fill(x, y, 1, 1, color); }
CJ_SMALL static void frame_rect(int x, int y, int w, int h, uint16_t color)
{
    fill(x, y, w, 1, color); fill(x, y + h - 1, w, 1, color);
    fill(x, y, 1, h, color); fill(x + w - 1, y, 1, h, color);
}
CJ_SMALL static const uint8_t *glyph(char ch)
{
    static const uint8_t blank[5] = {0};
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch >= '0' && ch <= '9') return font[ch - '0'];
    if (ch >= 'A' && ch <= 'Z') return font[10 + ch - 'A'];
    for (unsigned i = 0; i < sizeof punctuation / sizeof punctuation[0]; ++i)
        if ((uint8_t)ch == punctuation[i][0]) return punctuation[i] + 1;
    return blank;
}
/* Text with an optional background (TRANSPARENT keeps what is below). */
CJ_SMALL static void text(int x, int y, const char *s, unsigned scale, uint16_t color, uint16_t background)
{
    int h = 7 * (int)scale, w = 6 * (int)scale;
    if (y >= (int)band_top + ROWS || y + h <= (int)band_top) return;
    for (; *s && x < (int)FM1_SCREEN_WIDTH; ++s, x += w) {
        const uint8_t *shape = glyph(*s);
        for (int c = 0; c < w; ++c) {
            unsigned column = (unsigned)c / scale;
            for (int r = 0; r < h; ++r) {
                unsigned on = column < 5U && (shape[column] >> ((unsigned)r / scale) & 1U);
                if (on) pixel(x + c, y + r, color);
                else if (background != TRANSPARENT) pixel(x + c, y + r, background);
            }
        }
    }
}
CJ_SMALL static int text_width(const char *s, unsigned scale) { return (int)strlen(s) * 6 * (int)scale; }
CJ_SMALL static void text_center(int cx, int y, const char *s, unsigned scale, uint16_t color)
{
    text(cx - (text_width(s, scale) - (int)scale) / 2, y, s, scale, color, TRANSPARENT);
}
CJ_SMALL static void line(int x0, int y0, int x1, int y1, uint16_t color)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
CJ_SMALL static uint16_t dim_color(uint16_t c)
{
    unsigned r = (c >> 11) & 31U, g = (c >> 5) & 63U, b = c & 31U;
    return (uint16_t)(((r / 4U) << 11) | ((g / 4U) << 5) | (b / 4U));
}
CJ_SMALL static void number(char *out, int value)
{
    char tmp[12];
    unsigned n = 0, v = (unsigned)(value < 0 ? -value : value);
    do { tmp[n++] = (char)('0' + v % 10U); v /= 10U; } while (v && n < sizeof tmp);
    if (value < 0) *out++ = '-';
    while (n) *out++ = tmp[--n];
    *out = 0;
}
CJ_SMALL static void note_name(int midi, char *out)
{
    static const char *const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (midi < 0) midi = 0;
    strcpy(out, names[midi % 12]);
    number(out + strlen(out), midi / 12 - 1);
}


/* ------------------------------------------------------------ helpers */
CJ_SMALL static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
/* Speed-sensitive knobs: a slow turn moves one step per detent, a fast spin
 * covers the whole range in about one revolution. */
static uint32_t enc_time[7];
static int8_t enc_dir[7];
CJ_SMALL static int accelerate(unsigned e, int delta, unsigned span)
{
    uint32_t dt = frame_now - enc_time[e];
    int dir = delta > 0 ? 1 : -1, a = delta < 0 ? -delta : delta;
    enc_time[e] = frame_now;
    if (dir != enc_dir[e]) { enc_dir[e] = (int8_t)dir; dt = 1000U; }
    if (span < 24U) return delta;
    int mult = dt < 20U ? 10 : dt < 40U ? 7 : dt < 70U ? 4 : dt < 120U ? 2 : 1;
    if (a >= 3 && mult < 6) mult = 6;
    else if (a == 2 && mult < 3) mult = 3;
    int cap = span >= 100U ? 10 : span >= 48U ? 4 : 2;
    return delta * (mult < cap ? mult : cap);
}
CJ_SMALL static void say(const char *message)
{
    ui.notice = message;
    ui.notice_until = frame_now + 1500U;
}
CJ_SMALL static struct cj_pattern *pattern(void) { return &cj.pat[cj.pattern % CJ_PATTERNS]; }
CJ_SMALL static unsigned track_length(unsigned t) { unsigned l = pattern()->length[t]; return l ? l : 16U; }

/* --------------------------------------------------- virtual parameters */
/* Every knob on every page maps to one of these. */
enum {
    V_NONE, V_NOTE, V_LENGTH, V_LEVEL, V_SEND, V_TUNE, V_DECAY, V_TONE, V_DRIVE,
    V_CHORD, V_GATE, V_TEMPO, V_SWING, V_DTIME, V_FDBK, V_RETURN, V_CRUSH,
    V_ROOT, V_SCALE, V_ENG = 64 /* + engine parameter index */
};
static const char *const chord_names[] = {"NOTE", "MIN", "MIN7", "SUS4", "MADD9"};

CJ_SMALL static unsigned edit_pages(void)
{
    if (ui.track < CJ_DRUMS) return 2;
    unsigned engine = ui.track == T_ACID ? CJ_ACID : cj.engine;
    return 1U + (ui.track == T_SYNTH) + cj_engines[engine].edit_pages + 2U;
}
CJ_SMALL static unsigned knob_id(unsigned col)
{
    if (ui.page == P_FX) {
        static const uint8_t fx[2][4] = {{V_TEMPO, V_SWING, V_DTIME, V_FDBK}, {V_RETURN, V_CRUSH, V_ROOT, V_SCALE}};
        return fx[ui.fx_page & 1U][col];
    }
    if (ui.page == P_PRESET) return col == 0 ? V_TEMPO : col == 1 ? V_SWING : V_NONE;
    unsigned page = ui.edit_page;
    if (page == 0) { static const uint8_t first[4] = {V_NOTE, V_LENGTH, V_LEVEL, V_SEND}; return first[col]; }
    if (ui.track < CJ_DRUMS) return V_TUNE + col;
    if (ui.track == T_SYNTH) {
        if (page == 1) { static const uint8_t setup[4] = {V_CHORD, V_GATE, V_NONE, V_NONE}; return setup[col]; }
        --page;
    }
    unsigned engine = ui.track == T_ACID ? CJ_ACID : cj.engine;
    unsigned edit = cj_engines[engine].edit_pages;
    unsigned index = page - 1U < edit ? (page - 1U) * CJ_PAGE_PARAMS + col
                     : page - 1U == edit ? CJ_PARAM_ENV + col : CJ_PARAM_MOD + col;
    return V_ENG + index;
}
CJ_SMALL static const char *page_title(void)
{
    if (ui.edit_page == 0) return "STEP";
    if (ui.track < CJ_DRUMS) return "SOUND";
    unsigned page = ui.edit_page;
    if (ui.track == T_SYNTH) { if (page == 1) return "SETUP"; --page; }
    unsigned engine = ui.track == T_ACID ? CJ_ACID : cj.engine;
    unsigned edit = cj_engines[engine].edit_pages;
    return cj_engines[engine].page_title[page - 1U < edit ? page - 1U : page - 1U == edit ? CJ_EDIT_PAGES : CJ_EDIT_PAGES + 1U];
}
/* Name, range and current value of a virtual parameter. */
CJ_SMALL static const char *vp_info(unsigned id, int *value, int *lo, int *hi)
{
    struct cj_step *s = &pattern()->step[ui.track][ui.last_step[ui.track] % CJ_STEPS];
    unsigned engine = ui.track == T_ACID ? CJ_ACID : cj.engine;
    *lo = 0; *hi = 127; *value = 0;
    switch (id) {
    case V_NOTE: *lo = -24; *hi = 36; *value = s->note; return ui.track == T_PERC || cj_melodic(ui.track) ? "NOTE" : "";
    case V_LENGTH: *lo = 1; *hi = 16; *value = (int)track_length(ui.track); return "LENGTH";
    case V_LEVEL: *value = cj.level[ui.track]; return "LEVEL";
    case V_SEND: *value = cj.send[ui.track]; return "DELAY";
    case V_TUNE: case V_DECAY: case V_TONE: case V_DRIVE:
        *value = cj.drum[ui.track][id - V_TUNE]; return cj_drum_param[id - V_TUNE].name;
    case V_CHORD: *hi = 4; *value = cj.chord; return "CHORD";
    case V_GATE: *lo = 10; *hi = 100; *value = cj.gate; return "GATE";
    case V_TEMPO: *lo = 60; *hi = 200; *value = cj.tempo; return "TEMPO";
    case V_SWING: *hi = 50; *value = cj.swing; return "SWING";
    case V_DTIME: case V_FDBK: case V_RETURN: case V_CRUSH:
        *hi = cj_fx_param[id - V_DTIME].max; *value = cj.fx[id - V_DTIME]; return cj_fx_param[id - V_DTIME].name;
    case V_ROOT: *lo = 36; *hi = 59; *value = cj.root; return "ROOT";
    case V_SCALE: *hi = CJ_SCALES - 1; *value = cj.scale; return "SCALE";
    default:
        if (id >= V_ENG) {
            const struct cj_param *p = &cj_engines[engine].param[id - V_ENG];
            *hi = p->max; *value = cj.param[engine][id - V_ENG];
            return p->max ? p->name : "";
        }
        return "";
    }
}
CJ_SMALL static void vp_set(unsigned id, int v)
{
    struct cj_pattern *pat = pattern();
    struct cj_step *s = &pat->step[ui.track][ui.last_step[ui.track] % CJ_STEPS];
    unsigned engine = ui.track == T_ACID ? CJ_ACID : cj.engine;
    switch (id) {
    case V_NOTE:
        if (!(ui.track == T_PERC || cj_melodic(ui.track))) break;
        s->note = (int8_t)v; s->flags |= CJ_GATE; ui.note[ui.track] = (int8_t)v;
        break;
    case V_LENGTH: pat->length[ui.track] = (uint8_t)v; break;
    case V_LEVEL: cj.level[ui.track] = (uint8_t)v; break;
    case V_SEND: cj.send[ui.track] = (uint8_t)v; break;
    case V_TUNE: case V_DECAY: case V_TONE: case V_DRIVE: cj.drum[ui.track][id - V_TUNE] = (uint8_t)v; break;
    case V_CHORD: cj.chord = (uint8_t)v; break;
    case V_GATE: cj.gate = (uint8_t)v; break;
    case V_TEMPO: cj.tempo = (uint16_t)v; break;
    case V_SWING: cj.swing = (uint8_t)v; break;
    case V_DTIME: case V_FDBK: case V_RETURN: case V_CRUSH: cj.fx[id - V_DTIME] = (uint8_t)v; break;
    case V_ROOT: cj.root = (uint8_t)v; break;
    case V_SCALE: cj.scale = (uint8_t)v; break;
    default: if (id >= V_ENG) cj.param[engine][id - V_ENG] = (uint8_t)v; break;
    }
}
CJ_SMALL static void vp_text(unsigned id, int v, char *out)
{
    static const char *const notes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    unsigned engine = ui.track == T_ACID ? CJ_ACID : cj.engine;
    switch (id) {
    case V_NOTE:
        if (!(ui.track == T_PERC || cj_melodic(ui.track))) { strcpy(out, "-"); return; }
        note_name(cj_track_root(ui.track) + v, out); return;
    case V_CHORD: strcpy(out, chord_names[v % 5]); return;
    case V_DTIME: strcpy(out, cj_fx_param[0].names[v & 7]); return;
    case V_CRUSH: if (!v) { strcpy(out, "OFF"); return; } break;
    case V_ROOT: strcpy(out, notes[v % 12]); return;
    case V_SCALE: strcpy(out, cj_scale_names[v % CJ_SCALES]); return;
    default:
        if (id >= V_ENG) {
            const struct cj_param *p = &cj_engines[engine].param[id - V_ENG];
            if (p->kind == CJ_LIST) { strcpy(out, p->names[v <= p->max ? v : 0]); return; }
            if (p->kind == CJ_BIPOLAR) { int c = v - (int)p->max / 2; if (c > 0) *out++ = '+'; number(out, c); return; }
        }
        break;
    }
    number(out, v);
}
CJ_SMALL static void macro_text(unsigned m, char *out)
{
    int v = cj.macro[m];
    switch (cj.macro_id[m]) {
    case M_FILTER:
        if (v < 60) { strcpy(out, "LP"); number(out + 2, 60 - v); }
        else if (v > 68) { strcpy(out, "HP"); number(out + 2, v - 68); }
        else strcpy(out, "OPEN");
        return;
    case M_ROLL: { static const char *const z[5] = {"OFF", "1/8", "1/16", "1/32", "1/48"};
        strcpy(out, z[v < 13 ? 0 : v < 45 ? 1 : v < 76 ? 2 : v < 108 ? 3 : 4]); return; }
    case M_BUILD: { static const char *const z[6] = {"OFF", "HP", "ROLL", "FAST", "1/48", "DROP"};
        strcpy(out, z[v < 13 ? 0 : v < 38 ? 1 : v < 70 ? 2 : v < 96 ? 3 : v < 117 ? 4 : 5]); return; }
    case M_DENSITY: case M_DECAY: case M_KICK: { int c = v - 64; if (c > 0) *out++ = '+'; number(out, c); return; }
    default: if (!v) { strcpy(out, "OFF"); return; } number(out, v); return;
    }
}

/* --------------------------------------------------------- sequencing */
CJ_SMALL static void release_live_keys(void)
{
    for (unsigned k = 0; k < 27; ++k)
        if (ui.key_note[k] != 0xff) {
            (void)cj_event(CJ_EV_NOTE_OFF, ui.key_note[k] & 0x7fU, ui.key_note[k] & 0x80U ? 0x80U : 0U);
            ui.key_note[k] = 0xff;
        }
}
CJ_SMALL static void toggle_play(void)
{
    if (cj.playing) { (void)cj_event(CJ_EV_STOP, 0, 0); say("STOP"); }
    else { (void)cj_event(CJ_EV_START, 0, 0); say("PLAY"); }
}
CJ_SMALL static void select_track(unsigned t)
{
    ui.track = (uint8_t)(t % CJ_TRACKS);
    if (ui.edit_page >= edit_pages()) ui.edit_page = 0;
    if (!cj.playing && ui.track < CJ_DRUMS) (void)cj_event(CJ_EV_DRUM, ui.track, 100);
}
CJ_SMALL static void step_key(unsigned step)
{
    struct cj_pattern *p = pattern();
    unsigned t = ui.track;
    if (step >= track_length(t)) { say("PAST THE TRACK LENGTH"); return; }
    struct cj_step *s = &p->step[t][step];
    if (ui.accent_mode) { s->flags ^= CJ_ACCENT; s->flags |= CJ_GATE; }
    else if (s->flags & CJ_GATE) s->flags = 0;
    else { s->flags = CJ_GATE; s->note = ui.note[t]; }
    ui.last_step[t] = (uint8_t)step;
}
/* REC with keys: write into the step under the playhead (or the next one). */
CJ_SMALL static void record_hit(int note)
{
    unsigned t = ui.track, len = track_length(t);
    unsigned step = cj.playing ? (cj.tick + (cj_step_phase() > 140U ? 0U : len - 1U)) % len : ui.last_step[t] % len;
    struct cj_step *s = &pattern()->step[t][step];
    s->flags |= CJ_GATE;
    if (note >= -24) s->note = (int8_t)note;
    ui.last_step[t] = (uint8_t)(cj.playing ? step : (step + 1U) % len);
}

/* ------------------------------------------------------------ entering */
CJ_SMALL static void enter(uint32_t now)
{
    if (!ui.initialised) {
        cj_state_defaults();
        ui.initialised = 1;
        ui.track = T_KICK;
    }
    fm1_engine_pause();
    fm1_engine_stop();
    fm1_engine_resume();
    cj_dsp_init();
    memset(ui.key_note, 0xff, sizeof ui.key_note);
    memset(ui.band_hash, 0, sizeof ui.band_hash);
    ui.led_valid = 0;
    ui.rec = 0;
    cj.playing = 0;
    (void)cj_event(CJ_EV_ENGINE, cj.engine, 0);
    (void)cj_event(CJ_EV_HELLO, 0, 0);
    cj_set_audio_active(1);
    ui.active = 1;
    ui.page = P_SPLASH;
    ui.entered_at = now;
    ui.splash_until = now + SPLASH_MS;
    ui.frame_running = 0;
}
CJ_SMALL static void leave(void)
{
    release_live_keys();
    (void)cj_event(CJ_EV_STOP, 0, 0);
    (void)cj_event(CJ_EV_ALL_OFF, 0, 0);
    cj_set_audio_active(0);
    ui.active = 0;
    for (unsigned i = 0; i < 41; ++i) fm1_led_set(i, 0);
}

/* ------------------------------------------------------------ drawing */
CJ_SMALL static void draw_header(void)
{
    char buf[24];
    const struct cj_preset *pr = &cj_presets[cj.preset];
    number(buf, cj.tempo);
    text(6, 8, buf, 2, TEXT, TRANSPARENT);
    text(44, 15, "BPM", 1, DIM, TRANSPARENT);
    text(66, 4, pr->name, 1, cj_track_colors[cj.preset], TRANSPARENT);
    strcpy(buf, "P");
    number(buf + 1, cj.pattern + 1);
    if (cj.next_pattern != cj.pattern) { strcat(buf, ">"); number(buf + strlen(buf), cj.next_pattern + 1); }
    text(66, 16, buf, 1, ACCENT, TRANSPARENT);
    strcpy(buf, "BAR ");
    number(buf + 4, (int)(cj.bars & 7U) + 1);
    text(108, 16, buf, 1, cj.fill ? AMBER : DIM, TRANSPARENT);
    if (cj.evolve) text(156, 16, "EVO", 1, GREEN, TRANSPARENT);
    if (ui.keys_mode) text(156, 4, "KEYS", 1, AMBER, TRANSPARENT);
    char glyph_play[2] = {cj.playing ? (char)1 : '-', 0};
    text(196, 8, glyph_play, 2, cj.playing ? GREEN : DIM, TRANSPARENT);
    if (ui.rec) { char dot[2] = {2, 0}; text(218, 8, dot, 2, RED, TRANSPARENT); }
    fill(0, 29, 240, 1, PANEL);
}
CJ_SMALL static void draw_knob(unsigned col, const char *label, const char *value, uint16_t color)
{
    int x = 6 + 59 * (int)col;
    fill(x, 195, 54, 2, color);
    text(x, 200, label, 1, TEXT, TRANSPARENT);
    text(x, 212, value, strlen(value) <= 4 ? 2 : 1, color, TRANSPARENT);
}
CJ_SMALL static void draw_hint(const char *hint)
{
    const char *show = hint;
    uint16_t color = DIM;
    if (ui.notice && (int32_t)(ui.notice_until - frame_now) > 0) { show = ui.notice; color = AMBER; }
    text(6, 231, show, 1, color, TRANSPARENT);
}
CJ_SMALL static void draw_scope(int y, int h, uint16_t color)
{
    frame_rect(6, y, 228, h, PANEL);
    int mid = y + h / 2;
    unsigned start = 0;
    for (unsigned i = 1; i < 96U; ++i)
        if (frame_scope[i - 1] < 0 && frame_scope[i] >= 0) { start = i; break; }
    int previous = mid;
    for (int i = 0; i < 112; ++i) {
        int yy = mid - frame_scope[start + (unsigned)i] * (h / 2 - 3) / 128;
        if (i) line(6 + 2 * i, previous, 8 + 2 * i, yy, color);
        previous = yy;
    }
}
/* Eight lanes: one per track, sixteen steps each, coloured by track. */
CJ_SMALL static void draw_lanes(unsigned mute_view)
{
    const struct cj_pattern *p = pattern();
    for (unsigned t = 0; t < CJ_TRACKS; ++t) {
        int y = 33 + (int)t * 19;
        uint16_t color = cj_track_colors[t];
        unsigned muted = (cj.mute >> t) & 1U, len = track_length(t);
        unsigned flash = (frame_hits >> t) & 1U;
        if (t == ui.track && !mute_view) fill(0, y - 1, 240, 18, 0x1082);
        char label[6];
        memcpy(label, cj_track_names[t], 4); label[4] = 0;
        if (mute_view) { label[0] = (char)('1' + t); label[1] = ' '; memcpy(label + 2, cj_track_names[t], 3); label[5] = 0; }
        fill(1, y, 27, 15, flash && !muted ? color : BACK);
        text(2, y + 4, label, 1, flash && !muted ? BACK : muted ? PANEL : color, TRANSPARENT);
        unsigned head = cj.playing ? (unsigned)(cj.tick + len - 1U) % len : 255U;
        for (unsigned s = 0; s < CJ_STEPS; ++s) {
            int x = 32 + (int)s * 13;
            const struct cj_step *st = &p->step[t][s];
            uint16_t c;
            if (s >= len) c = BACK;
            else if (st->flags & CJ_GATE) c = muted ? PANEL : (st->flags & CJ_ACCENT) ? color : dim_color(color) | 0x2104;
            else c = (s & 4U) ? 0x0841 : 0x18c3;
            fill(x, y + 1, 11, 13, c);
            if ((st->flags & CJ_GATE) && (st->flags & (CJ_SLIDE | CJ_RATCHET)) && s < len)
                fill(x + 2, y + 10, 7, 2, (st->flags & CJ_RATCHET) ? TEXT : BACK);
            if (s == head) frame_rect(x - 1, y, 13, 15, TEXT);
            if (t == ui.track && !mute_view && s == ui.last_step[t] && !cj.playing) frame_rect(x - 1, y, 13, 15, ACCENT);
        }
    }
}
CJ_SMALL static void draw_macros(void)
{
    char buf[12];
    for (unsigned m = 0; m < CJ_MACROS; ++m) {
        macro_text(m, buf);
        int x = 6 + 59 * (int)m, w = (int)cj.macro[m] * 54 / 127;
        draw_knob(m, cj_macro_names[cj.macro_id[m]], buf, cj_track_colors[(m * 2U + 1U) & 7U]);
        fill(x, 195, w, 2, TEXT);
    }
}
CJ_SMALL static void draw_patterns(void)
{
    char buf[4];
    for (unsigned i = 0; i < CJ_PATTERNS; ++i) {
        int x = 6 + (int)i * 29;
        uint16_t c = i == cj.pattern ? GREEN : i == cj.next_pattern ? AMBER : PANEL;
        fill(x, 196, 26, 30, c);
        buf[0] = 'P'; buf[1] = (char)('1' + i); buf[2] = 0;
        text(x + 2, 205, buf, 2, i == cj.pattern || i == cj.next_pattern ? BACK : TEXT, TRANSPARENT);
    }
}
CJ_SMALL static void draw_edit(void)
{
    char buf[16], title[24];
    uint16_t color = ui.page == P_FX ? ACCENT : cj_track_colors[ui.track];
    unsigned pages = ui.page == P_FX ? 2U : edit_pages(), page = ui.page == P_FX ? ui.fx_page : ui.edit_page;
    if (ui.page == P_FX) strcpy(title, "MASTER FX");
    else { strcpy(title, cj_track_names[ui.track]); strcat(title, " "); strcat(title, page_title()); }
    text(6, 36, title, 2, color, TRANSPARENT);
    number(buf, (int)page + 1); strcat(buf, "/"); number(buf + strlen(buf), (int)pages);
    text(206, 40, buf, 1, DIM, TRANSPARENT);
    for (unsigned col = 0; col < 4; ++col) {
        unsigned id = knob_id(col);
        int v, lo, hi;
        const char *name = vp_info(id, &v, &lo, &hi);
        int x = 6 + 59 * (int)col;
        if (!id || !*name) continue;
        int filled = (v - lo) * 60 / (hi > lo ? hi - lo : 1);
        fill(x + 8, 58, 38, 60 - filled, DEEP);
        fill(x + 8, 58 + 60 - filled, 38, filled, dim_color(color));
        fill(x + 8, 58 + 60 - filled, 38, 2, color);
        vp_text(id, v, buf);
        draw_knob(col, name, buf, color);
    }
    draw_scope(126, 64, color);
}
CJ_SMALL static void draw_presets(void)
{
    char buf[8];
    text(6, 34, "PRESETS", 2, TEXT, TRANSPARENT);
    for (unsigned i = 0; i < CJ_PRESETS; ++i) {
        int y = 52 + (int)i * 16;
        unsigned sel = ui.preset_cursor == i;
        if (sel) fill(4, y - 2, 232, 15, dim_color(cj_track_colors[i]));
        buf[0] = (char)('1' + i); buf[1] = 0;
        text(8, y + 2, buf, 1, sel ? TEXT : DIM, TRANSPARENT);
        text(22, y + 2, cj_presets[i].name, 1, cj_track_colors[i], TRANSPARENT);
        number(buf, cj_presets[i].tempo);
        text(112, y + 2, buf, 1, DIM, TRANSPARENT);
        text(136, y + 2, cj_macro_names[cj_presets[i].macro[0]], 1, sel ? TEXT : DIM, TRANSPARENT);
        if (cj.preset == i) text(226, y + 2, "*", 1, GREEN, TRANSPARENT);
    }
    text(6, 182, cj_presets[ui.preset_cursor].about, 1, TEXT, TRANSPARENT);
    for (unsigned col = 0; col < 2; ++col) {
        int v, lo, hi;
        const char *name = vp_info(knob_id(col), &v, &lo, &hi);
        number(buf, v);
        draw_knob(col, name, buf, ACCENT);
    }
}
CJ_SMALL static void draw_splash(void)
{
    static const char hello[] = "CALMY JANE";
    static const uint16_t rainbow[] = {0xf800, 0xfbe0, 0xffe0, 0x07e0, 0x07ff, 0x001f, 0xf81f, 0xf810, 0xfd20, 0x07f0};
    uint32_t t = frame_now - ui.entered_at;
    fill(0, 0, 240, 240, BACK);
    for (unsigned r = 0; r < 4; ++r) {
        int radius = (int)((t / 8U + r * 40U) % 160U);
        frame_rect(120 - radius, 120 - radius, radius * 2, radius * 2, dim_color(rainbow[(r * 3U + t / 300U) % 10U]));
    }
    text_center(120, 52, "HELLO", 4, TEXT);
    int x = 120 - (text_width(hello, 2) * 3 / 2 - 3) / 2;
    for (unsigned i = 0; i < sizeof hello - 1; ++i) {
        char ch[2] = {hello[i], 0};
        unsigned phase = (t / 40U + i * 6U) % 24U;
        int wobble = phase < 12U ? (int)phase - 6 : 18 - (int)phase;
        text(x + (int)i * 18, 104 + wobble, ch, 3, rainbow[(i + t / 150U) % 10U], TRANSPARENT);
    }
    text_center(120, 166, "TEK GROOVEBOX", 2, DIM);
    text_center(120, 196, "HOLD OCT- + OCT+ TO RETURN", 1, 0x630c);
}
CJ_SMALL static void draw_scene(void)
{
    if (ui.page == P_SPLASH) { draw_splash(); return; }
    fill(0, 0, 240, 240, BACK);
    draw_header();
    unsigned mute_view = ui.mute_latched || ui.mute_hold;
    switch (ui.page) {
    case P_PRESET: draw_presets(); draw_hint("WHITE 1-8 LOAD  HOME BACK"); break;
    case P_EDIT: case P_FX: draw_edit(); draw_hint(ui.page == P_FX ? "SELECT PAGE  SEQ BACK" : "EDIT NEXT PAGE  SEQ BACK"); break;
    default:
        draw_lanes(mute_view);
        if (mute_view) { draw_patterns(); draw_hint("WHITE 1-8 MUTE  9-16 PATTERN"); }
        else {
            draw_macros();
            draw_hint(ui.rec ? "REC: KEYS RECORD INTO THE TRACK"
                      : ui.keys_mode ? "KEYS PLAY THE TRACK  SCL BACK"
                      : ui.accent_mode ? "WHITE KEYS SET ACCENTS"
                      : "BLACK TRACK  WHITE STEPS  ARP NEW");
        }
        break;
    }
}

/* Render and transfer changed bands; bounded work per control tick. */
CJ_SMALL static void paint(uint32_t now)
{
    if (!ui.frame_running) {
        if (now - ui.frame_at < 33U) return;
        ui.frame_at = now;
        ui.frame_running = 1;
        ui.band = 0;
        frame_now = now;
        cj_scope_read(frame_scope, sizeof frame_scope);
        frame_hits = ui.hit_show;
    }
    while (ui.band < BANDS) {
        int pending = fm1_screen_pending();
        if (pending > 0) return;
        if (pending < 0) memset(ui.band_hash, 0, sizeof ui.band_hash);
        if (fm1_millis() - now >= 4U) return;
        band_top = ui.band * ROWS;
        draw_scene();
        uint32_t hash = 2166136261U;
        for (unsigned i = 0; i < FM1_SCREEN_WIDTH * ROWS; ++i) hash = (hash ^ band_pixels[i]) * 16777619U;
        hash |= 1U;
        if (hash != ui.band_hash[ui.band]) {
            if (fm1_screen_submit(0, band_top, FM1_SCREEN_WIDTH, ROWS, band_pixels, FM1_SCREEN_WIDTH * ROWS) == 0)
                ui.band_hash[ui.band] = hash;
            else ui.band_hash[ui.band] = 0;
        }
        ++ui.band;
    }
    ui.frame_running = 0;
}

CJ_SMALL static void set_led(unsigned index, unsigned on)
{
    on = on != 0;
    if (ui.led_valid && ui.led[index] == on) return;
    ui.led[index] = (uint8_t)on;
    fm1_led_set(index, (int)on);
}
CJ_SMALL static void update_leds(uint32_t keys, uint32_t now)
{
    unsigned blink = (now / 120U) & 1U, mute_view = ui.mute_latched || ui.mute_hold;
    set_led(PLAY, cj.playing);
    set_led(REC, ui.rec && (blink || !cj.playing));
    set_led(HOME, ui.page == P_PRESET);
    set_led(EDIT, ui.page == P_EDIT);
    set_led(FX, ui.page == P_FX);
    set_led(SEQ, ui.page == P_PLAY);
    set_led(GLO, ui.mute_latched);
    set_led(LFO, cj.evolve);
    set_led(SCL, ui.keys_mode);
    set_led(ENV, cj.fill);
    set_led(ARP, 0); set_led(SAVE, 0);
    set_led(OCT_DOWN, ui.mute_hold || (ui.keys_mode && ui.octave < 0));
    set_led(OCT_UP, ui.keys_mode && ui.octave > 0);
    uint32_t bits = 0;
    const struct cj_pattern *p = pattern();
    if (ui.page == P_PRESET) bits = 1U << white_keys[cj.preset];
    else if (mute_view) {
        for (unsigned t = 0; t < CJ_TRACKS; ++t)
            if (!((cj.mute >> t) & 1U) && !(((ui.hit_show >> t) & 1U) && blink)) bits |= 1U << white_keys[t];
        bits |= 1U << white_keys[8 + cj.pattern];
        if (cj.next_pattern != cj.pattern && blink) bits |= 1U << white_keys[8 + cj.next_pattern];
    } else if (ui.keys_mode || ui.rec) bits = keys;
    else {
        unsigned len = track_length(ui.track), head = cj.playing ? (unsigned)(cj.tick + len - 1U) % len : 255U;
        for (unsigned s = 0; s < 16U; ++s) {
            const struct cj_step *st = &p->step[ui.track][s];
            unsigned on = s < len && (st->flags & CJ_GATE) && (!ui.accent_mode || (st->flags & CJ_ACCENT));
            if (s == head) on = !on || blink;
            if (on) bits |= 1U << white_keys[s];
        }
    }
    /* Black keys: the selected track glows, the others flash when they play. */
    if (!mute_view && ui.page != P_PRESET && !ui.keys_mode && !ui.rec) {
        for (unsigned t = 0; t < CJ_TRACKS; ++t)
            if (t == ui.track ? !(((ui.hit_show >> t) & 1U) && blink) : ((ui.hit_show >> t) & 1U)) bits |= 1U << black_keys[t];
        if (ui.accent_mode) bits |= 1U << black_keys[8];
    }
    for (unsigned k = 0; k < 27; ++k) set_led(14U + k, bits & (1U << k));
    ui.led_valid = 1;
}

/* -------------------------------------------------------------- input */
CJ_SMALL static void handle_keys(uint32_t pressed, uint32_t released)
{
    unsigned mute_view = ui.mute_latched || ui.mute_hold;
    for (unsigned k = 0; k < 27; ++k) {
        uint32_t bit = 1U << k;
        if (released & bit) {
            if (ui.key_note[k] != 0xff) {
                (void)cj_event(CJ_EV_NOTE_OFF, ui.key_note[k] & 0x7fU, ui.key_note[k] & 0x80U ? 0x80U : 0U);
                ui.key_note[k] = 0xff;
            }
            continue;
        }
        if (!(pressed & bit)) continue;
        int white = -1, black = -1;
        for (unsigned i = 0; i < 16; ++i) if (white_keys[i] == k) white = (int)i;
        for (unsigned i = 0; i < 11; ++i) if (black_keys[i] == k) black = (int)i;
        if (ui.page == P_PRESET) {
            if (white >= 0 && white < CJ_PRESETS) {
                cj_preset_load((unsigned)white);
                ui.preset_cursor = (uint8_t)white;
                (void)cj_event(CJ_EV_ENGINE, cj.engine, 0);
                say(cj_presets[white].name);
            }
            continue;
        }
        if (mute_view) {
            if (white >= 0 && white < 8) { cj.mute ^= (uint8_t)(1U << white); ui.mute_used = 1; }
            else if (white >= 8) {
                cj.next_pattern = (uint8_t)(white - 8);
                if (!cj.playing) cj.pattern = cj.next_pattern;
                ui.mute_used = 1;
                say(cj.playing ? "PATTERN QUEUED FOR NEXT BAR" : "PATTERN SELECTED");
            }
            continue;
        }
        if (ui.keys_mode || ui.rec) {
            if (ui.track < CJ_DRUMS) {
                (void)cj_event(CJ_EV_DRUM, ui.track, black >= 0 ? 70 : 110);
                if (ui.rec) record_hit(ui.track == T_PERC ? (int)k - 7 : -99);
            } else {
                int midi = 53 + (int)k + 12 * ui.octave + (ui.track == T_ACID ? -12 : 0);
                midi = clampi(midi, 0, 127);
                unsigned synth = ui.track == T_SYNTH ? 0x80U : 0U;
                ui.key_note[k] = (uint8_t)(midi | (int)synth);
                (void)cj_event(CJ_EV_NOTE_ON, (uint8_t)midi, (uint8_t)(100U | synth));
                if (ui.rec) record_hit(midi - cj_track_root(ui.track));
            }
            continue;
        }
        if (white >= 0) step_key((unsigned)white);
        else if (black >= 0 && black < CJ_TRACKS) select_track((unsigned)black);
        else if (black == 8) { ui.accent_mode = !ui.accent_mode; say(ui.accent_mode ? "ACCENT MODE" : "STEP MODE"); }
        else if (black == 9) { cj_generate(pattern(), ui.track); say("NEW TRACK PATTERN"); }
        else if (black == 10) { cj_track_clear(pattern(), ui.track); say("TRACK CLEARED"); }
    }
}
CJ_SMALL static void handle_knobs(const int16_t *enc)
{
    if (ui.page == P_SPLASH) return;
    if (enc[6]) select_track((unsigned)((int)ui.track + (enc[6] > 0 ? 1 : CJ_TRACKS - 1)) % CJ_TRACKS);
    int page_delta = enc[0] + enc[1];
    if (ui.page == P_PRESET) {
        if (page_delta) ui.preset_cursor = (uint8_t)clampi(ui.preset_cursor + page_delta, 0, CJ_PRESETS - 1);
    } else if (ui.page == P_EDIT && page_delta) {
        ui.edit_page = (uint8_t)clampi(ui.edit_page + page_delta, 0, (int)edit_pages() - 1);
    } else if (ui.page == P_FX && page_delta) ui.fx_page = (uint8_t)clampi(ui.fx_page + page_delta, 0, 1);
    for (unsigned col = 0; col < 4; ++col) {
        int d = enc[2 + col];
        if (!d) continue;
        if (ui.page == P_PLAY) {
            int v = cj.macro[col] + accelerate(2U + col, d, 127);
            cj.macro[col] = (uint8_t)clampi(v, 0, 127);
            continue;
        }
        unsigned id = knob_id(col);
        int v, lo, hi;
        const char *name = vp_info(id, &v, &lo, &hi);
        if (!id || !*name) continue;
        vp_set(id, clampi(v + accelerate(2U + col, d, (unsigned)(hi - lo)), lo, hi));
        if (id == V_NOTE && !cj.playing) {
            int midi = cj_track_root(ui.track) + pattern()->step[ui.track][ui.last_step[ui.track]].note;
            if (ui.track == T_PERC) (void)cj_event(CJ_EV_DRUM, T_PERC, 100);
            else {
                unsigned synth = ui.track == T_SYNTH ? 0x80U : 0U;
                (void)cj_event(CJ_EV_NOTE_ON, (uint8_t)midi, (uint8_t)(90U | synth));
                (void)cj_event(CJ_EV_NOTE_OFF, (uint8_t)midi, (uint8_t)synth);
            }
        }
    }
}
CJ_SMALL static void handle_buttons(uint32_t buttons, uint32_t pressed, uint32_t released, uint32_t now)
{
    if (pressed & BUTTON(HOME)) { ui.page = ui.page == P_PRESET ? P_PLAY : P_PRESET; ui.preset_cursor = cj.preset; }
    if (pressed & BUTTON(SEQ)) ui.page = P_PLAY;
    if (pressed & BUTTON(EDIT)) {
        if (ui.page == P_EDIT) ui.edit_page = (uint8_t)((ui.edit_page + 1U) % edit_pages());
        ui.page = P_EDIT;
    }
    if (pressed & BUTTON(FX)) { if (ui.page == P_FX) ui.fx_page ^= 1U; ui.page = P_FX; }
    if (pressed & BUTTON(PLAY)) toggle_play();
    if (pressed & BUTTON(GLO)) { ui.mute_latched = !ui.mute_latched; if (ui.mute_latched) ui.page = P_PLAY; }
    if (pressed & BUTTON(LFO)) { cj.evolve = !cj.evolve; say(cj.evolve ? "EVOLVE ON: CHANGES EVERY 8 BARS" : "EVOLVE OFF"); }
    if (pressed & BUTTON(ENV)) { cj.fill = 1; say("FILL!"); }
    if (pressed & BUTTON(SCL)) { ui.keys_mode = !ui.keys_mode; release_live_keys(); say(ui.keys_mode ? "KEYS PLAY THE SELECTED TRACK" : "KEYS EDIT STEPS"); }
    if (pressed & BUTTON(REC)) { ui.rec = !ui.rec; ui.page = P_PLAY; say(ui.rec ? "RECORD: PLAY KEYS" : "RECORD OFF"); }
    if (pressed & BUTTON(SAVE)) {
        unsigned next = (cj.pattern + 1U) % CJ_PATTERNS;
        cj.pat[next] = *pattern();
        cj.next_pattern = (uint8_t)next;
        if (!cj.playing) cj.pattern = (uint8_t)next;
        say("COPIED TO THE NEXT PATTERN");
    }
    /* ARP: tap for a variation, hold for a brand new groove. */
    if (pressed & BUTTON(ARP)) { ui.arp_at = now | 1U; ui.arp_long = 0; }
    if ((buttons & BUTTON(ARP)) && ui.arp_at && !ui.arp_long && now - ui.arp_at >= 700U) {
        ui.arp_long = 1;
        cj_generate(pattern(), -1);
        say("BRAND NEW GROOVE");
    }
    if ((released & BUTTON(ARP)) && ui.arp_at) {
        if (!ui.arp_long) { cj_variation(pattern(), 1); say("VARIATION"); }
        ui.arp_at = 0;
    }
    /* OCT-: hold for mute mode (KEYS mode: octave down). OCT+: octave up. */
    if (ui.keys_mode || ui.rec) {
        int o = !!(pressed & BUTTON(OCT_UP)) - !!(pressed & BUTTON(OCT_DOWN));
        if ((buttons & 3U) != 3U && o) ui.octave = (int8_t)clampi(ui.octave + o, -3, 3);
        ui.mute_hold = 0;
    } else ui.mute_hold = (buttons & BUTTON(OCT_DOWN)) && !(buttons & BUTTON(OCT_UP));
}

/* Panel task. The stock image calls this once the OCT- + OCT+ gesture has
 * been held; the first call enters the mode, the same gesture leaves it. */
CJ_SMALL int cj_panel(const struct fm1_controls *controls)
{
    uint32_t now = fm1_millis();
    const uint32_t both = BUTTON(OCT_DOWN) | BUTTON(OCT_UP);
    int toggled = 0;
    if ((controls->buttons & both) == both) {
        if (!ui.combo_since) ui.combo_since = now | 1U;
        else if (!ui.combo_fired && now - ui.combo_since >= ENTRY_HOLD_MS) { ui.combo_fired = 1; toggled = 1; }
    } else ui.combo_since = ui.combo_fired = 0;

    if (!ui.active) {
        ui.combo_since = now | 1U;
        ui.combo_fired = 1;
        enter(now);
        ui.prev_buttons = controls->buttons;
        ui.prev_keys = controls->keys;
        ui.ignore_buttons = controls->buttons;
        return CJ_OWNED;
    }
    if (toggled) { leave(); return CJ_RETURNED; }

    (void)groove_master_update(controls->knob);
    frame_now = now;
    uint32_t buttons = controls->buttons & ~ui.ignore_buttons;
    ui.ignore_buttons &= controls->buttons;
    uint32_t pressed = buttons & ~ui.prev_buttons, released = ui.prev_buttons & ~buttons;
    uint32_t key_pressed = controls->keys & ~ui.prev_keys, key_released = ui.prev_keys & ~controls->keys;
    /* Remember which tracks played recently, for flashing lanes and keys. */
    uint8_t hits = cj.hits;
    if (hits) { cj.hits = 0; ui.hit_show |= hits; ui.hit_at = now; }
    else if (now - ui.hit_at > 70U) ui.hit_show = 0;

    if (ui.page == P_SPLASH) {
        if ((int32_t)(now - ui.splash_until) >= 0 || ((pressed || key_pressed) && now - ui.entered_at > 400U)) {
            ui.page = P_PLAY;
            pressed = key_pressed = 0;
        }
        handle_keys(0, key_released);
    } else {
        handle_buttons(buttons, pressed, released, now);
        handle_keys(key_pressed, key_released);
        handle_knobs(controls->encoders);
    }
    /* EVOLVE: a variation lands every 8 bars, after the fill bar. */
    if (cj.evolve && cj.playing && cj.bars != ui.evolved_bar) {
        ui.evolved_bar = cj.bars;
        if ((cj.bars & 7U) == 0 && cj.bars) { cj_variation(pattern(), 1); say("EVOLVED"); }
    }
    ui.prev_buttons = buttons;
    ui.prev_keys = controls->keys;
    update_leds(controls->keys, now);
    paint(now);
    return CJ_OWNED;
}

/* MIDI input while active: notes to the selected melodic track (or ACID),
 * start/stop to the sequencer. Runs on the routing task with its own ring. */
CJ_SMALL int cj_midi(const uint8_t *m, size_t n)
{
    if (!ui.active || !m || !n) return 0;
    unsigned status = m[0] & 0xf0U, synth = ui.track == T_SYNTH ? 0x80U : 0U;
    if (status == 0x90 && n >= 3 && m[2]) { (void)cj_event_midi(CJ_EV_NOTE_ON, m[1], (uint8_t)((m[2] & 0x7fU) | synth)); return 1; }
    if ((status == 0x80 || (status == 0x90 && n >= 3 && !m[2])) && n >= 2) { (void)cj_event_midi(CJ_EV_NOTE_OFF, m[1], (uint8_t)synth); return 1; }
    if (m[0] == 0xfa) { (void)cj_event_midi(CJ_EV_START, 0, 0); return 1; }
    if (m[0] == 0xfc) { (void)cj_event_midi(CJ_EV_STOP, 0, 0); return 1; }
    return 1;
}
