/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave: Calmy Jane panel. Entry gesture, greeting splash, synth menu,
 * parameter pages and the step sequencer editor. Control task only. */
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

enum { P_SPLASH, P_MENU, P_EDIT, P_ENV, P_MOD, P_FX, P_SEQ };

static const uint8_t white_keys[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t black_keys[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
static const char *const black_labels[11] = {"ACC", "SLD", "TIE", "OCT-", "OCT+", "<<", ">>", "GEN", "MUT", "CLR", "X2"};

static struct {
    uint8_t initialised, active, page, edit_page, seq_page, menu, rec, cursor, step_page;
    int8_t octave;
    uint32_t combo_since, combo_fired;
    uint32_t prev_buttons, prev_keys, ignore_buttons;
    uint8_t key_note[27];
    uint32_t splash_until, entered_at;
    const char *notice;
    uint32_t notice_until;
    char notice_text[40];
    uint8_t glo_used;
    /* painter */
    uint32_t band_hash[15];
    uint8_t band, frame_running;
    uint32_t frame_at;
    uint8_t led[41], led_valid;
} ui;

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

/* --------------------------------------------------------- parameters */
CJ_SMALL static const struct cj_param *page_param(unsigned col, unsigned *value_index, uint8_t **store)
{
    const struct cj_engine_desc *e = &cj_engines[cj.engine];
    unsigned index;
    if (ui.page == P_FX) { *store = cj.fx; *value_index = col; return &cj_fx_param[col]; }
    if (ui.page == P_ENV) index = CJ_PARAM_ENV + col;
    else if (ui.page == P_MOD) index = CJ_PARAM_MOD + col;
    else index = ui.edit_page * CJ_PAGE_PARAMS + col;
    *store = cj.param[cj.engine];
    *value_index = index;
    return &e->param[index];
}
CJ_SMALL static void param_value(const struct cj_param *p, unsigned v, char *out)
{
    switch (p->kind) {
    case CJ_LIST: strcpy(out, p->names[v <= p->max ? v : 0]); break;
    case CJ_BIPOLAR: {
        int c = (int)v - (int)p->max / 2;
        if (c > 0) { *out++ = '+'; }
        number(out, c);
        break;
    }
    case CJ_OFF_NUM: if (!v) { strcpy(out, "OFF"); break; } /* fall through */
    default: number(out, (int)v); break;
    }
}
CJ_SMALL static int accelerate(int delta, unsigned max)
{
    int a = delta < 0 ? -delta : delta;
    if (max < 32U) return delta;
    return delta * (a >= 3 ? 4 : a == 2 ? 2 : 1);
}
CJ_SMALL static void adjust(uint8_t *value, int delta, unsigned max)
{
    int v = (int)*value + delta;
    *value = (uint8_t)(v < 0 ? 0 : v > (int)max ? (int)max : v);
}
CJ_SMALL static void say(const char *message)
{
    ui.notice = message;
    ui.notice_until = frame_now + 1500U;
}

/* ----------------------------------------------------------- sequence */
CJ_SMALL static struct cj_pattern *pattern(void) { return &cj.pat[cj.pattern % CJ_PATTERNS]; }
CJ_SMALL static unsigned pattern_length(void) { unsigned l = pattern()->length; return l ? l : 16U; }
CJ_SMALL static int step_root(void) { return (int)cj_engines[cj.engine].root + cj.root_shift; }

CJ_SMALL static void select_engine(unsigned engine)
{
    if (engine >= CJ_ENGINES) return;
    cj.engine = (uint8_t)engine;
    ui.menu = (uint8_t)engine;
    ui.octave = cj_engines[engine].key_octave;
    if (ui.edit_page >= cj_engines[engine].edit_pages) ui.edit_page = 0;
    (void)cj_event(CJ_EV_ENGINE, (uint8_t)engine, 0);
}
CJ_SMALL static void release_live_keys(void)
{
    for (unsigned k = 0; k < 27; ++k)
        if (ui.key_note[k] != 0xff) { (void)cj_event(CJ_EV_NOTE_OFF, ui.key_note[k], 0); ui.key_note[k] = 0xff; }
}
CJ_SMALL static void toggle_play(void)
{
    if (cj.playing) { (void)cj_event(CJ_EV_STOP, 0, 0); say("STOP"); }
    else { (void)cj_event(CJ_EV_START, 0, 0); say("PLAY"); }
}
CJ_SMALL static void record_note(int midi)
{
    struct cj_pattern *p = pattern();
    unsigned length = pattern_length();
    int rel = midi - step_root() - (cj.playing ? cj.transpose : 0);
    if (rel < -24) rel = -24;
    if (rel > 48) rel = 48;
    unsigned step = ui.cursor % length;
    if (cj.playing) {
        step = cj.play_step % length;
        if (cj_step_phase() > 140U) step = (step + 1U) % length;  /* quantize forward */
    }
    p->step[step].note = (int8_t)rel;
    p->step[step].flags = (uint8_t)((p->step[step].flags & (CJ_ACCENT | CJ_SLIDE)) | CJ_GATE);
    if (!cj.playing) ui.cursor = (uint8_t)((step + 1U) % length);
    else ui.cursor = (uint8_t)step;
    ui.step_page = (uint8_t)(ui.cursor / 16U);
}
CJ_SMALL static void seq_black_key(unsigned function)
{
    struct cj_pattern *p = pattern();
    unsigned length = pattern_length();
    struct cj_step *s = &p->step[ui.cursor % length];
    switch (function) {
    case 0: s->flags ^= CJ_ACCENT; s->flags |= CJ_GATE; say(s->flags & CJ_ACCENT ? "ACCENT ON" : "ACCENT OFF"); break;
    case 1: s->flags ^= CJ_SLIDE; s->flags |= CJ_GATE; say(s->flags & CJ_SLIDE ? "SLIDE ON" : "SLIDE OFF"); break;
    case 2: s->flags ^= CJ_TIE; s->flags |= CJ_GATE; say(s->flags & CJ_TIE ? "TIE ON" : "TIE OFF"); break;
    case 3: if (s->note > -24) s->note = (int8_t)(s->note - 12); s->flags |= CJ_GATE; say("STEP OCTAVE DOWN"); break;
    case 4: if (s->note < 36) s->note = (int8_t)(s->note + 12); s->flags |= CJ_GATE; say("STEP OCTAVE UP"); break;
    case 5: cj_pattern_shift(p, -1); say("SHIFT LEFT"); break;
    case 6: cj_pattern_shift(p, 1); say("SHIFT RIGHT"); break;
    case 7: cj_pattern_generate(p, cj.engine); say("NEW GROOVE GENERATED"); break;
    case 8: cj_pattern_mutate(p); say("MUTATED"); break;
    case 9: cj_pattern_clear(p); say("PATTERN CLEARED"); break;
    default:
        if (length <= 16U) {
            for (unsigned i = 0; i < length; ++i) p->step[i + length] = p->step[i];
            p->length = (uint8_t)(length * 2U);
            say("LENGTH DOUBLED");
        } else say("ALREADY 32 STEPS");
        break;
    }
}
CJ_SMALL static void seq_step_key(unsigned slot)
{
    struct cj_pattern *p = pattern();
    unsigned length = pattern_length();
    unsigned step = ui.step_page * 16U + slot;
    if (step >= length) { say("PAST PATTERN END"); return; }
    struct cj_step *s = &p->step[step];
    if (!(s->flags & CJ_GATE)) {
        s->flags |= CJ_GATE;
        /* New steps take the note of the step being edited. */
        if (ui.cursor != step && (p->step[ui.cursor % length].flags & CJ_GATE)) s->note = p->step[ui.cursor % length].note;
    } else if (ui.cursor == step) s->flags = 0;
    ui.cursor = (uint8_t)step;
}

/* ------------------------------------------------------------ entering */
CJ_SMALL static void enter(uint32_t now)
{
    if (!ui.initialised) {
        cj_state_defaults();
        ui.initialised = 1;
        ui.octave = cj_engines[cj.engine].key_octave;
    }
    /* Stop the stock instrument cleanly; its state is kept for the return. */
    fm1_engine_pause();
    fm1_engine_stop();
    fm1_engine_resume();
    cj_dsp_init();
    memset(ui.key_note, 0xff, sizeof ui.key_note);
    memset(ui.band_hash, 0, sizeof ui.band_hash);
    ui.led_valid = 0;
    ui.rec = 0;
    cj.playing = 0;
    cj.transpose = 0;
    (void)cj_event(CJ_EV_ENGINE, cj.engine, 0);
    (void)cj_event(CJ_EV_HELLO, 0, 1);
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
    const struct cj_engine_desc *e = &cj_engines[cj.engine];
    fill(0, 0, 240, 30, BACK);
    number(buf, cj.tempo);
    text(8, 8, buf, 2, TEXT, TRANSPARENT);
    text(46, 15, "BPM", 1, DIM, TRANSPARENT);
    text(72, 8, e->name, 2, e->color, TRANSPARENT);
    /* pattern + step */
    strcpy(buf, "P");
    number(buf + 1, cj.pattern + 1);
    if (cj.next_pattern != cj.pattern) { strcat(buf, ">"); number(buf + strlen(buf), cj.next_pattern + 1); }
    text(150, 4, buf, 1, ACCENT, TRANSPARENT);
    char step[8];
    number(step, (cj.playing ? cj.play_step : ui.cursor) + 1);
    strcpy(buf, step);
    strcat(buf, "/");
    number(buf + strlen(buf), (int)pattern_length());
    text(150, 16, buf, 1, DIM, TRANSPARENT);
    /* transport */
    char glyph_play[2] = {cj.playing ? (char)1 : '-', 0};
    text(200, 8, glyph_play, 2, cj.playing ? GREEN : DIM, TRANSPARENT);
    if (ui.rec) { char dot[2] = {2, 0}; text(220, 8, dot, 2, RED, TRANSPARENT); }
    if (cj.keys_transpose) text(200, 0, "TRN", 1, AMBER, TRANSPARENT);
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
    fill(8, mid, 224, 1, DEEP);
    /* Trigger on a rising zero crossing so the waveform stands still. */
    unsigned start = 0;
    for (unsigned i = 1; i < 96U; ++i)
        if (frame_scope[i - 1] < 0 && frame_scope[i] >= 0) { start = i; break; }
    int previous = mid;
    for (int i = 0; i < 112; ++i) {
        int v = frame_scope[start + (unsigned)i];
        int yy = mid - v * (h / 2 - 3) / 128;
        if (i) line(6 + 2 * i, previous, 8 + 2 * i, yy, color);
        previous = yy;
    }
}
CJ_SMALL static void draw_params(const char *title, unsigned page_index, unsigned page_count)
{
    const struct cj_engine_desc *e = &cj_engines[cj.engine];
    uint16_t color = ui.page == P_FX ? ACCENT : e->color;
    char buf[32];
    text(8, 36, title, 2, color, TRANSPARENT);
    if (page_count > 1) {
        number(buf, (int)page_index + 1);
        strcat(buf, "/");
        number(buf + strlen(buf), (int)page_count);
        text(206, 40, buf, 1, DIM, TRANSPARENT);
    }
    for (unsigned col = 0; col < 4; ++col) {
        unsigned index;
        uint8_t *store;
        const struct cj_param *p = page_param(col, &index, &store);
        int x = 6 + 59 * (int)col;
        if (!p->max) { draw_knob(col, "", "", PANEL); continue; }
        unsigned v = store[index];
        int height = 64;
        int filled = (int)(v * (unsigned)height / p->max);
        fill(x + 8, 56, 38, height - filled, DEEP);
        fill(x + 8, 56 + height - filled, 38, filled, dim_color(color));
        fill(x + 8, 56 + height - filled, 38, 2, color);
        param_value(p, v, buf);
        draw_knob(col, p->name, buf, color);
    }
    draw_scope(126, 64, color);
}
CJ_SMALL static void draw_splash(void)
{
    static const char hello[] = "CALMY JANE";
    static const uint16_t rainbow[] = {0xf800, 0xfbe0, 0xffe0, 0x07e0, 0x07ff, 0x001f, 0xf81f, 0xf810, 0xfd20, 0x07f0};
    uint32_t t = frame_now - ui.entered_at;
    fill(0, 0, 240, 240, BACK);
    /* Expanding rings behind the greeting. */
    for (unsigned r = 0; r < 4; ++r) {
        int radius = (int)((t / 8U + r * 40U) % 160U);
        uint16_t c = dim_color(rainbow[(r * 3U + t / 300U) % 10U]);
        frame_rect(120 - radius, 120 - radius, radius * 2, radius * 2, c);
    }
    text_center(120, 52, "HELLO", 4, TEXT);
    int x = 120 - (text_width(hello, 2) * 3 / 2 - 3) / 2;
    for (unsigned i = 0; i < sizeof hello - 1; ++i) {
        char ch[2] = {hello[i], 0};
        unsigned phase = (t / 40U + i * 6U) % 24U;
        int wobble = phase < 12U ? (int)phase - 6 : 18 - (int)phase;
        text(x + (int)i * 18, 104 + wobble, ch, 3, rainbow[(i + t / 150U) % 10U], TRANSPARENT);
    }
    text_center(120, 170, "CALMVAVE SYNTH MODE", 1, DIM);
    text_center(120, 190, "HOLD OCT- + OCT+ TO RETURN", 1, PANEL | 0x4208);
}
CJ_SMALL static void draw_menu(void)
{
    char buf[8];
    text(8, 36, "PICK A SYNTH", 2, TEXT, TRANSPARENT);
    for (unsigned i = 0; i < CJ_ENGINES; ++i) {
        const struct cj_engine_desc *e = &cj_engines[i];
        int y = 56 + (int)i * 30;
        unsigned selected = ui.menu == i;
        if (selected) { fill(6, y, 228, 27, dim_color(e->color)); frame_rect(6, y, 228, 27, e->color); }
        number(buf, (int)i + 1);
        text(12, y + 7, buf, 2, selected ? TEXT : DIM, TRANSPARENT);
        text(36, y + 7, e->name, 2, e->color, TRANSPARENT);
        text(128, y + 10, e->tagline, 1, selected ? TEXT : DIM, TRANSPARENT);
        if (cj.engine == i) text(222, y + 10, "*", 1, GREEN, TRANSPARENT);
    }
    const char *about = cj_engines[ui.menu].about;
    /* Wrap the description over two lines of up to 38 characters. */
    char first[40];
    unsigned n = (unsigned)strlen(about), cut = n;
    if (n > 38U) { cut = 38U; while (cut && about[cut] != ' ') --cut; if (!cut) cut = 38U; }
    memcpy(first, about, cut);
    first[cut] = 0;
    text(8, 178, first, 1, TEXT, TRANSPARENT);
    if (cut < n) text(8, 188, about + cut + (about[cut] == ' '), 1, TEXT, TRANSPARENT);
    number(buf, cj.tempo);
    draw_knob(0, "TEMPO", buf, ACCENT);
    number(buf, cj.swing);
    draw_knob(1, "SWING", buf, ACCENT);
    number(buf, cj.fx[2]);
    draw_knob(2, "DELAY", buf, ACCENT);
    param_value(&cj_fx_param[3], cj.fx[3], buf);
    draw_knob(3, "CRUSH", buf, ACCENT);
}
CJ_SMALL static void draw_sequencer(void)
{
    const struct cj_engine_desc *e = &cj_engines[cj.engine];
    const struct cj_pattern *p = pattern();
    unsigned length = pattern_length();
    static const char *const titles[3] = {"STEPS", "GROOVE", "GENERATE"};
    char buf[40], name[8];
    text(8, 36, "SEQ", 2, e->color, TRANSPARENT);
    text(48, 36, titles[ui.seq_page % 3U], 2, TEXT, TRANSPARENT);
    strcpy(buf, ui.step_page ? "17-32" : "1-16");
    text(200, 40, buf, 1, length > 16U ? ACCENT : DIM, TRANSPARENT);
    unsigned playing_step = cj.playing ? cj.play_step : 255U;
    for (unsigned i = 0; i < 16U; ++i) {
        unsigned step = ui.step_page * 16U + i;
        int x = 6 + 29 * (int)(i % 8U), y = 54 + 36 * (int)(i / 8U);
        if (step >= length) { fill(x, y, 27, 33, DEEP); continue; }
        const struct cj_step *s = &p->step[step];
        uint16_t bg = step == playing_step ? PLAYHEAD : (i & 4U) ? 0x10a2 : PANEL;
        fill(x, y, 27, 33, bg);
        if (s->flags & CJ_GATE) {
            if (s->flags & CJ_TIE) text(x + 3, y + 4, "TIE", 1, DIM, TRANSPARENT);
            else {
                note_name(step_root() + s->note, name);
                name[strlen(name) - 1] = 0;                    /* letter(s) */
                text(x + 3, y + 3, name, 1, TEXT, TRANSPARENT);
                char oct[4];
                number(oct, (step_root() + s->note) / 12 - 1);
                text(x + 3, y + 12, oct, 1, DIM, TRANSPARENT);
            }
            if (s->flags & CJ_ACCENT) fill(x + 2, y + 24, 10, 6, AMBER);
            if (s->flags & CJ_SLIDE) fill(x + 15, y + 26, 10, 3, ACCENT);
        } else text(x + 10, y + 12, "-", 1, DIM, TRANSPARENT);
        if (step == ui.cursor) frame_rect(x - 1, y - 1, 29, 35, TEXT);
    }
    /* Black key legend, drawn like a little keyboard strip. */
    text(8, 130, "BLACK KEYS:", 1, DIM, TRANSPARENT);
    int lx = 8, ly = 142;
    for (unsigned i = 0; i < 11U; ++i) {
        int w = text_width(black_labels[i], 1) + 4;
        if (lx + w > 234) { lx = 8; ly += 12; }
        fill(lx, ly - 2, w, 11, PANEL);
        text(lx + 2, ly, black_labels[i], 1, i < 5U ? AMBER : i < 7U ? ACCENT : GREEN, TRANSPARENT);
        lx += w + 3;
    }
    /* Selected step detail. */
    const struct cj_step *s = &p->step[ui.cursor % length];
    strcpy(buf, "STEP ");
    number(buf + strlen(buf), ui.cursor + 1);
    if (s->flags & CJ_GATE) {
        strcat(buf, "  ");
        note_name(step_root() + s->note, buf + strlen(buf));
        if (s->flags & CJ_ACCENT) strcat(buf, " ACC");
        if (s->flags & CJ_SLIDE) strcat(buf, " SLIDE");
        if (s->flags & CJ_TIE) strcat(buf, " TIE");
    } else strcat(buf, "  REST");
    text(8, 172, buf, 1, TEXT, TRANSPARENT);
    if (ui.rec) text(8, 182, cj.playing ? "LIVE REC: PLAY KEYS IN TIME" : "STEP REC: KEYS WRITE + ADVANCE", 1, RED, TRANSPARENT);

    switch (ui.seq_page % 3U) {
    case 0:
        if (s->flags & CJ_GATE) note_name(step_root() + s->note, buf); else strcpy(buf, "REST");
        draw_knob(0, "NOTE", buf, e->color);
        number(buf, (int)length); draw_knob(1, "LENGTH", buf, e->color);
        number(buf, cj.swing); draw_knob(2, "SWING", buf, e->color);
        number(buf, cj.tempo); draw_knob(3, "TEMPO", buf, e->color);
        break;
    case 1:
        number(buf, cj.gate); strcat(buf, "%"); draw_knob(0, "GATE", buf, e->color);
        note_name(step_root(), buf); draw_knob(1, "ROOT", buf, e->color);
        strcpy(buf, "P"); number(buf + 1, cj.next_pattern + 1); draw_knob(2, "PATTERN", buf, e->color);
        draw_knob(3, "KEYS", cj.keys_transpose ? "TRNS" : "PLAY", e->color);
        break;
    default:
        number(buf, cj.gen_density); draw_knob(0, "DENSITY", buf, GREEN);
        number(buf, cj.gen_accent); draw_knob(1, "ACCENTS", buf, GREEN);
        number(buf, cj.gen_slide); draw_knob(2, "SLIDES", buf, GREEN);
        draw_knob(3, "SCALE", cj_scale_names[cj.gen_scale % CJ_SCALES], GREEN);
        break;
    }
}
CJ_SMALL static void draw_scene(void)
{
    const struct cj_engine_desc *e = &cj_engines[cj.engine];
    if (ui.page == P_SPLASH) { draw_splash(); return; }
    fill(0, 0, 240, 240, BACK);
    draw_header();
    switch (ui.page) {
    case P_MENU: draw_menu(); draw_hint("KEYS 1-4 / SELECT  EDIT TO TWEAK"); break;
    case P_EDIT: {
        char title[24];
        strcpy(title, e->page_title[ui.edit_page]);
        draw_params(title, ui.edit_page, e->edit_pages);
        draw_hint("EDIT NEXT PAGE  ENV  LFO  FX  SEQ");
        break;
    }
    case P_ENV: draw_params(e->page_title[CJ_EDIT_PAGES], 0, 1); draw_hint("ENV PAGE  HOME SYNTHS"); break;
    case P_MOD: draw_params(e->page_title[CJ_EDIT_PAGES + 1], 0, 1); draw_hint("LFO BUTTON: PER-SYNTH MOD"); break;
    case P_FX: draw_params("DELAY + CRUSH", 0, 1); draw_hint("FX: SYNCED PING-PONG DELAY"); break;
    default:
        draw_sequencer();
        draw_hint(ui.rec ? "REC TO FINISH  PLAY START/STOP"
                         : "WHITE STEPS  ARP NEW  GLO MUTATE");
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
    unsigned blink = (now / 150U) & 1U;
    set_led(PLAY, cj.playing);
    set_led(REC, ui.rec && (blink || !cj.playing));
    set_led(HOME, ui.page == P_MENU);
    set_led(EDIT, ui.page == P_EDIT);
    set_led(ENV, ui.page == P_ENV);
    set_led(LFO, ui.page == P_MOD);
    set_led(FX, ui.page == P_FX);
    set_led(SEQ, ui.page == P_SEQ);
    set_led(SCL, cj.keys_transpose);
    set_led(ARP, 0); set_led(GLO, 0); set_led(SAVE, 0);
    set_led(OCT_DOWN, ui.octave < cj_engines[cj.engine].key_octave);
    set_led(OCT_UP, ui.octave > cj_engines[cj.engine].key_octave);
    uint32_t bits = 0;
    if (ui.page == P_SEQ && !ui.rec) {
        const struct cj_pattern *p = pattern();
        unsigned length = pattern_length();
        for (unsigned i = 0; i < 16U; ++i) {
            unsigned step = ui.step_page * 16U + i;
            if (step < length && (p->step[step].flags & CJ_GATE)) bits |= 1U << white_keys[i];
            if (step == ui.cursor && blink) bits ^= 1U << white_keys[i];
            if (cj.playing && step == cj.play_step) bits ^= 1U << white_keys[i];
        }
    } else if (ui.page == P_MENU) {
        bits = 1U << white_keys[ui.menu];
    } else {
        bits = keys;
        if (cj.playing) bits |= 1U << white_keys[cj.play_step % 16U];
    }
    for (unsigned k = 0; k < 27; ++k) set_led(14U + k, bits & (1U << k));
    ui.led_valid = 1;
}

/* -------------------------------------------------------------- input */
CJ_SMALL static void handle_keys(uint32_t keys, uint32_t pressed, uint32_t released, unsigned glo_held)
{
    int key_shift = 12 * ui.octave;
    for (unsigned k = 0; k < 27; ++k) {
        uint32_t bit = 1U << k;
        if (released & bit) {
            if (ui.key_note[k] != 0xff) { (void)cj_event(CJ_EV_NOTE_OFF, ui.key_note[k], 0); ui.key_note[k] = 0xff; }
            continue;
        }
        if (!(pressed & bit)) continue;
        int slot = -1, black = -1;
        for (unsigned i = 0; i < 16; ++i) if (white_keys[i] == k) slot = (int)i;
        for (unsigned i = 0; i < 11; ++i) if (black_keys[i] == k) black = (int)i;
        if (glo_held && slot >= 0 && slot < CJ_PATTERNS) {
            cj.next_pattern = (uint8_t)slot;
            if (!cj.playing) cj.pattern = (uint8_t)slot;
            ui.glo_used = 1;
            say(cj.playing ? "PATTERN QUEUED FOR NEXT BAR" : "PATTERN SELECTED");
            continue;
        }
        if (ui.page == P_MENU && slot >= 0 && slot < CJ_ENGINES) {
            select_engine((unsigned)slot);
            continue;
        }
        if (ui.page == P_SEQ && !ui.rec) {
            if (slot >= 0) seq_step_key((unsigned)slot);
            else if (black >= 0) seq_black_key((unsigned)black);
            continue;
        }
        int midi = 53 + (int)k + key_shift;
        if (midi < 0) midi = 0;
        if (midi > 127) midi = 127;
        if (cj.keys_transpose && cj.playing && !ui.rec) {
            cj.transpose = (int8_t)(midi - 60 - 12 * cj_engines[cj.engine].key_octave);
            continue;
        }
        if (ui.rec) record_note(midi);
        ui.key_note[k] = (uint8_t)midi;
        (void)cj_event(CJ_EV_NOTE_ON, (uint8_t)midi, 100);
    }
    (void)keys;
}
CJ_SMALL static void handle_knobs(const int16_t *enc)
{
    if (ui.page == P_SPLASH) return;
    if (ui.page == P_MENU) {
        int sel = (int)ui.menu + enc[0] + enc[1] + enc[6];
        if (sel != ui.menu) ui.menu = (uint8_t)(sel < 0 ? 0 : sel >= CJ_ENGINES ? CJ_ENGINES - 1 : sel);
        if (enc[2]) { int t = (int)cj.tempo + accelerate(enc[2], 200); cj.tempo = (uint16_t)(t < 40 ? 40 : t > 240 ? 240 : t); }
        if (enc[3]) adjust(&cj.swing, enc[3], 50);
        if (enc[4]) adjust(&cj.fx[2], accelerate(enc[4], 127), 127);
        if (enc[5]) adjust(&cj.fx[3], accelerate(enc[5], 127), 127);
        return;
    }
    if (ui.page == P_SEQ) {
        struct cj_pattern *p = pattern();
        unsigned length = pattern_length();
        int page = (int)ui.seq_page + enc[0] + enc[1];
        ui.seq_page = (uint8_t)(page < 0 ? 0 : page > 2 ? 2 : page);
        if (enc[6]) {
            int c = ((int)ui.cursor + enc[6]) % (int)length;
            ui.cursor = (uint8_t)(c < 0 ? c + (int)length : c);
            ui.step_page = (uint8_t)(ui.cursor / 16U);
        }
        struct cj_step *s = &p->step[ui.cursor % length];
        switch (ui.seq_page) {
        case 0:
            if (enc[2]) {
                int n = (int)s->note + enc[2];
                s->note = (int8_t)(n < -24 ? -24 : n > 48 ? 48 : n);
                s->flags |= CJ_GATE;
                (void)cj_event(CJ_EV_NOTE_ON, (uint8_t)(step_root() + s->note), 90);
                (void)cj_event(CJ_EV_NOTE_OFF, (uint8_t)(step_root() + s->note), 0);
            }
            if (enc[3]) {
                int l = (int)length + enc[3];
                p->length = (uint8_t)(l < 1 ? 1 : l > CJ_STEPS ? CJ_STEPS : l);
                if (ui.cursor >= p->length) ui.cursor = (uint8_t)(p->length - 1U);
                ui.step_page = (uint8_t)(ui.cursor / 16U);
            }
            if (enc[4]) adjust(&cj.swing, enc[4], 50);
            if (enc[5]) { int t = (int)cj.tempo + accelerate(enc[5], 200); cj.tempo = (uint16_t)(t < 40 ? 40 : t > 240 ? 240 : t); }
            break;
        case 1:
            if (enc[2]) { int g = (int)cj.gate + enc[2] * 5; cj.gate = (uint8_t)(g < 10 ? 10 : g > 100 ? 100 : g); }
            if (enc[3]) { int r = cj.root_shift + enc[3]; cj.root_shift = (int8_t)(r < -12 ? -12 : r > 12 ? 12 : r); }
            if (enc[4]) {
                int n = (int)cj.next_pattern + enc[4];
                cj.next_pattern = (uint8_t)(n < 0 ? 0 : n >= CJ_PATTERNS ? CJ_PATTERNS - 1 : n);
                if (!cj.playing) cj.pattern = cj.next_pattern;
            }
            if (enc[5]) { cj.keys_transpose = enc[5] > 0; if (!cj.keys_transpose) cj.transpose = 0; }
            break;
        default:
            if (enc[2]) adjust(&cj.gen_density, accelerate(enc[2], 127), 127);
            if (enc[3]) adjust(&cj.gen_accent, accelerate(enc[3], 127), 127);
            if (enc[4]) adjust(&cj.gen_slide, accelerate(enc[4], 127), 127);
            if (enc[5]) adjust(&cj.gen_scale, enc[5], CJ_SCALES - 1);
            break;
        }
        return;
    }
    if (ui.page == P_EDIT) {
        int page = (int)ui.edit_page + enc[0] + enc[1];
        int last = (int)cj_engines[cj.engine].edit_pages - 1;
        ui.edit_page = (uint8_t)(page < 0 ? 0 : page > last ? last : page);
    }
    for (unsigned col = 0; col < 4; ++col) {
        if (!enc[2 + col]) continue;
        unsigned index;
        uint8_t *store;
        const struct cj_param *p = page_param(col, &index, &store);
        if (!p->max) continue;
        adjust(&store[index], p->kind == CJ_LIST ? enc[2 + col] : accelerate(enc[2 + col], p->max), p->max);
    }
}
CJ_SMALL static void handle_buttons(uint32_t buttons, uint32_t pressed, uint32_t released)
{
    if (pressed & BUTTON(HOME)) { ui.page = P_MENU; ui.menu = cj.engine; }
    if (pressed & BUTTON(EDIT)) {
        if (ui.page == P_MENU) select_engine(ui.menu);
        if (ui.page == P_EDIT) ui.edit_page = (uint8_t)((ui.edit_page + 1U) % cj_engines[cj.engine].edit_pages);
        ui.page = P_EDIT;
    }
    if (pressed & BUTTON(ENV)) ui.page = P_ENV;
    if (pressed & BUTTON(LFO)) ui.page = P_MOD;
    if (pressed & BUTTON(FX)) ui.page = P_FX;
    if (pressed & BUTTON(SEQ)) {
        if (ui.page == P_SEQ) ui.seq_page = (uint8_t)((ui.seq_page + 1U) % 3U);
        ui.page = P_SEQ;
    }
    if (pressed & BUTTON(PLAY)) toggle_play();
    if (pressed & BUTTON(REC)) {
        ui.rec = !ui.rec;
        if (ui.rec) { ui.page = P_SEQ; say(cj.playing ? "LIVE RECORD" : "STEP RECORD FROM CURSOR"); }
        else say("RECORD OFF");
    }
    if (pressed & BUTTON(ARP)) { cj_pattern_generate(pattern(), cj.engine); say("NEW GROOVE GENERATED"); }
    if (pressed & BUTTON(SCL)) {
        cj.keys_transpose = !cj.keys_transpose;
        if (!cj.keys_transpose) cj.transpose = 0;
        say(cj.keys_transpose ? "KEYS TRANSPOSE THE PATTERN" : "KEYS PLAY THE SYNTH");
    }
    if (pressed & BUTTON(GLO)) ui.glo_used = 0;
    if ((released & BUTTON(GLO)) && !ui.glo_used) { cj_pattern_mutate(pattern()); say("MUTATED  (HOLD GLO + KEY = PATTERN)"); }
    if (pressed & BUTTON(SAVE)) {
        /* Copy the pattern into the next slot and switch there: instant variation. */
        unsigned next = (cj.pattern + 1U) % CJ_PATTERNS;
        cj.pat[next] = *pattern();
        cj.next_pattern = (uint8_t)next;
        if (!cj.playing) cj.pattern = (uint8_t)next;
        say("COPIED TO NEXT PATTERN");
    }
    /* Octave buttons: step page on SEQ for long patterns, keyboard octave elsewhere. */
    int octave = !!(pressed & BUTTON(OCT_UP)) - !!(pressed & BUTTON(OCT_DOWN));
    if ((buttons & (BUTTON(OCT_UP) | BUTTON(OCT_DOWN))) == (BUTTON(OCT_UP) | BUTTON(OCT_DOWN))) octave = 0;
    if (octave) {
        if (ui.page == P_SEQ && !ui.rec && pattern_length() > 16U) {
            ui.step_page = octave > 0 ? 1 : 0;
            if (ui.cursor / 16U != ui.step_page) ui.cursor = (uint8_t)(ui.step_page * 16U);
        } else {
            int o = ui.octave + octave;
            ui.octave = (int8_t)(o < -3 ? -3 : o > 3 ? 3 : o);
            say(octave > 0 ? "OCTAVE UP" : "OCTAVE DOWN");
        }
    }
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
        /* The entry gesture is still held: it must be released before it can
         * act again as the exit gesture. */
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
    ui.ignore_buttons &= controls->buttons;           /* until released */
    uint32_t pressed = buttons & ~ui.prev_buttons, released = ui.prev_buttons & ~buttons;
    uint32_t key_pressed = controls->keys & ~ui.prev_keys, key_released = ui.prev_keys & ~controls->keys;

    if (ui.page == P_SPLASH) {
        /* Any key or button skips the splash once the greeting has started. */
        if ((int32_t)(now - ui.splash_until) >= 0 || ((pressed || key_pressed) && now - ui.entered_at > 400U)) {
            ui.page = P_MENU;
            ui.menu = cj.engine;
            pressed = key_pressed = 0;
        }
    } else {
        handle_buttons(buttons, pressed, released);
        handle_keys(controls->keys, key_pressed, key_released, (buttons & BUTTON(GLO)) != 0);
        handle_knobs(controls->encoders);
    }
    /* Released keys always stop their notes, even across pages. */
    if (ui.page == P_SPLASH) handle_keys(controls->keys, 0, key_released, 0);
    ui.prev_buttons = buttons;
    ui.prev_keys = controls->keys;
    update_leds(controls->keys, now);
    paint(now);
    return CJ_OWNED;
}

/* MIDI input while active: notes to the current synth, start/stop to the
 * sequencer. Runs on the routing task, which owns its own event ring. */
CJ_SMALL int cj_midi(const uint8_t *m, size_t n)
{
    if (!ui.active || !m || !n) return 0;
    unsigned status = m[0] & 0xf0U;
    if (status == 0x90 && n >= 3 && m[2]) { (void)cj_event_midi(CJ_EV_NOTE_ON, m[1], m[2]); return 1; }
    if ((status == 0x80 || (status == 0x90 && n >= 3 && !m[2])) && n >= 2) { (void)cj_event_midi(CJ_EV_NOTE_OFF, m[1], 0); return 1; }
    if (m[0] == 0xfa) { (void)cj_event_midi(CJ_EV_START, 0, 0); return 1; }
    if (m[0] == 0xfc) { (void)cj_event_midi(CJ_EV_STOP, 0, 0); return 1; }
    return 1; /* swallow everything else while the stock engine is parked */
}
