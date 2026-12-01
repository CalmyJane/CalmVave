/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * CalmVave overlay: one contiguous RAM image linked at the stock image's
 * cj_overlay_ram buffer (CJ_LOAD, passed with --defsym), header first. */
ENTRY(cj_overlay_header)
SECTIONS
{
    . = CJ_LOAD;
    .cj_image :
    {
        KEEP(*(.cj_header))
        . = ALIGN(4);
        *(.text .text.* .volatile_ram_code .volatile_ram_code.* .spi_code .spi_code.*)
        . = ALIGN(4);
        *(.rodata .rodata.* .srodata .srodata.*)
        . = ALIGN(4);
        *(.data .data.* .sdata .sdata.* .volatile_ram .volatile_ram.*)
        . = ALIGN(4);
        __cj_image_end = .;
    }
    .cj_bss (NOLOAD) :
    {
        *(.bss .bss.* .sbss .sbss.* COMMON)
        . = ALIGN(4);
        __cj_bss_end = .;
    }
    /DISCARD/ : { *(.comment) *(.note .note.*) *(.ARM.attributes) }
}
