/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* DOOM.BIN pod 0x20400000.  Pamiec po zatrzymaniu radia (fabryczna .data/sterta, juz
 * nieuzywana).  Sterta konczy sie przed pula DMA 0x2084C000 (zostawiamy ja w spokoju,
 * choc program startowy zatrzymuje kanaly DMA).  Stos 0x209F0000 (crt0.S). */
ENTRY(_start)
SECTIONS
{
  . = 0x20400000;
  .text : { KEEP(*(.text.start)) *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) }
  .ARM.exidx : { *(.ARM.exidx*) }
  .data : { *(.data .data.*) . = ALIGN(4); }
  . = ALIGN(4);
  __image_end = .;
  .bss (NOLOAD) : { __bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(4); __bss_end = .; }
  . = ALIGN(16);
  __heap_start = .;
  __heap_end = 0x2084C000;
  /DISCARD/ : { *(.comment) *(.ARM.attributes) }
}
