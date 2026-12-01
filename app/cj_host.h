/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave: ABI between the stock firmware image and the Calmy Jane overlay.
 *
 * The stock image has no room left in Flash, so the Calmy Jane mode is built
 * separately as an overlay and stored in a reserved strip at the top of the
 * sample area of the user Flash partition. Holding OCT- and OCT+ for a second
 * makes the stock image copy it into a static RAM buffer, check its CRC and
 * hand it the panel and the audio path. Every call across the boundary goes
 * through a function pointer, so both sides keep the standard calling ABI.
 * Without a valid overlay the gesture does nothing and stock behaviour is
 * unchanged. */
#ifndef CJ_HOST_H
#define CJ_HOST_H
#include <stddef.h>
#include <stdint.h>
#include "fm1.h"

#define CJ_OVERLAY_MAGIC 0x314a4d43U       /* "CMJ1" */
#define CJ_OVERLAY_ABI 1U
/* User Flash strip [450560, 516096): directly below the DX7 library sectors.
 * Sample banks up to 380928 bytes (~16.6 s) stay below it; a larger bank
 * overwrites the overlay, which then fails its CRC and is simply not run. */
#define CJ_FLASH_OFFSET 450560U
#define CJ_FLASH_BYTES 65536U
#define CJ_RAM_BYTES (112U * 1024U)

enum { CJ_STOCK = 0, CJ_OWNED = 1, CJ_RETURNED = 2 };

struct cj_host {
    uint32_t abi;
    uint32_t (*millis)(void);
    void (*led_set)(unsigned key, int on);
    int (*screen_submit)(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t *pixels, size_t count);
    int (*screen_pending)(void);
    void (*engine_pause)(void);
    void (*engine_resume)(void);
    void (*engine_stop)(void);
    int (*master_update)(unsigned adc);
    const uint8_t *(*flash_map)(uint32_t offset, size_t bytes);
};

struct cj_overlay_header {
    uint32_t magic, abi;
    const void *load;          /* link address: must equal the RAM buffer */
    const void *image_end;     /* end of code + initialised data */
    const void *bss_end;       /* end of zero-initialised data */
    uint32_t crc;              /* CRC-32 of the image with this field zero */
    uint32_t sample_offset;    /* greeting sample, relative to the blob start */
    uint32_t sample_bytes;
    /* Panel task. First call after the gesture enters the mode; returns
     * CJ_OWNED, or CJ_RETURNED when the mode hands the panel back. */
    int (*panel)(const struct fm1_controls *controls, const struct cj_host *host);
    /* Audio ISR: one FM1_BLOCK_FRAMES stereo block of signed Q23. */
    void (*render)(int32_t *output);
    /* MIDI routing task: nonzero when consumed. */
    int (*midi)(const uint8_t *message, size_t bytes);
    uint32_t reserved[5];
};

/* Stock-image side (app/cj_host.c). */
extern void (*volatile cj_render_hook)(int32_t *output);
extern int (*volatile cj_midi_hook)(const uint8_t *message, size_t bytes);
int cj_panel_hook(const struct fm1_controls *controls);

#endif
