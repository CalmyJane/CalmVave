/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave: the stock image's side of the Calmy Jane overlay. Kept tiny: the
 * stock firmware fills the Flash image area almost exactly. */
#include "cj_host.h"
#include "instrument.h"
#include "fm1_device.h"
#include "fm1_engine_control.h"
#include <string.h>

void (*volatile cj_render_hook)(int32_t *output);
int (*volatile cj_midi_hook)(const uint8_t *message, size_t bytes);

static const struct cj_host host = {
    CJ_OVERLAY_ABI, fm1_millis, fm1_led_set, fm1_screen_submit, fm1_screen_pending,
    fm1_engine_pause, fm1_engine_resume, fm1_engine_stop, groove_master_update, fm1_flash_map};
static const struct cj_overlay_header *overlay;
static uint32_t held_since;
static uint8_t active, latched;

#ifdef FM1_HOST_TEST
/* The browser simulator links the overlay sources in directly. */
extern const struct cj_overlay_header cj_overlay_header;
static const struct cj_overlay_header *load(void) { return &cj_overlay_header; }
#else
uint8_t cj_overlay_ram[CJ_RAM_BYTES] __attribute__((aligned(32)));
static uint32_t loaded_crc;
/* A newly installed overlay replaces the one in RAM on the next entry. The
 * FM-1 often keeps running on USB power when switched "off". */
static __attribute__((cold, minsize)) int stale(void)
{
    uint32_t crc;
    return !fm1_flash_read(CJ_FLASH_OFFSET + offsetof(struct cj_overlay_header, crc), &crc, sizeof crc) && crc != loaded_crc;
}
static __attribute__((cold, minsize)) const struct cj_overlay_header *load(void)
{
    struct cj_overlay_header *h = (struct cj_overlay_header *)cj_overlay_ram;
    if (fm1_flash_read(CJ_FLASH_OFFSET, h, sizeof *h) || h->magic != CJ_OVERLAY_MAGIC ||
        h->load != cj_overlay_ram)
        return NULL;
    uint32_t image = (uint32_t)((const uint8_t *)h->image_end - cj_overlay_ram);
    uint32_t total = (uint32_t)((const uint8_t *)h->bss_end - cj_overlay_ram);
    if (image < sizeof *h || image > total || total > CJ_RAM_BYTES || image > CJ_FLASH_BYTES ||
        fm1_flash_read(CJ_FLASH_OFFSET, h, image))
        return NULL;
    uint32_t crc = h->crc;
    h->crc = 0;
    if (~groove_crc32(~0U, h, image) != crc || h->abi != CJ_OVERLAY_ABI) { h->magic = 0; return NULL; }
    loaded_crc = crc;
    memset(cj_overlay_ram + image, 0, total - image);
    fm1_device_fence();
    return h;
}
#endif

__attribute__((minsize)) int cj_panel_hook(const struct fm1_controls *controls)
{
    if (!active) {
        if ((controls->buttons & 3U) != 3U) { held_since = latched = 0; return CJ_STOCK; }
        uint32_t now = fm1_millis();
        if (!held_since) held_since = now | 1U;
        if (latched || now - held_since < 1000U) return CJ_STOCK;
        latched = 1;
#ifndef FM1_HOST_TEST
        if (overlay && stale()) overlay = NULL;
#endif
        if (!overlay) overlay = load();
        if (!overlay) return CJ_STOCK;
        active = 1;
        cj_midi_hook = overlay->midi;
        cj_render_hook = overlay->render;
    }
    int r = overlay->panel(controls, &host);
    if (r == CJ_RETURNED) { active = 0; cj_render_hook = NULL; cj_midi_hook = NULL; }
    return r;
}
