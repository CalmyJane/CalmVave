/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave: overlay header and entry points.
 *
 * On hardware this header is the first thing in the overlay image (section
 * .cj_header, see tools/calmyjane/overlay.ld). The packer fills in the CRC and
 * the greeting sample location after linking. The browser simulator links the
 * same sources straight into the stock simulator instead. */
#include "cj_int.h"

const struct cj_host *cj_host;

static int overlay_panel(const struct fm1_controls *controls, const struct cj_host *host);

#ifdef CJ_OVERLAY
extern char __cj_image_end[], __cj_bss_end[];
__attribute__((section(".cj_header"), used))
struct cj_overlay_header cj_overlay_header = {
    CJ_OVERLAY_MAGIC, CJ_OVERLAY_ABI, &cj_overlay_header, __cj_image_end, __cj_bss_end,
    0, 0, 0, overlay_panel, cj_render, cj_midi, {0}};
#else
struct cj_overlay_header cj_overlay_header = {
    CJ_OVERLAY_MAGIC, CJ_OVERLAY_ABI, &cj_overlay_header, 0, 0,
    0, 0, 0, overlay_panel, cj_render, cj_midi, {0}};
#endif

static int overlay_panel(const struct fm1_controls *controls, const struct cj_host *host)
{
    if (!cj_host) {
        cj_host = host;
#ifdef CJ_OVERLAY
        /* Read through a volatile view: the packer patched these after linking. */
        const volatile struct cj_overlay_header *h = &cj_overlay_header;
        uint32_t bytes = h->sample_bytes;
        cj_hello_set(bytes ? host->flash_map(CJ_FLASH_OFFSET + h->sample_offset, bytes) : NULL, bytes);
#endif
    }
    return cj_panel(controls);
}
