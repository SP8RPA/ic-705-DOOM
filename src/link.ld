/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* DOOM.BIN pod 0x20400000.  Pamiec po zatrzymaniu radia (fabryczna .data/sterta, juz
 * nieuzywana).  Stos 0x209F0000 (crt0.S).  Uklad pamieci: patrz nizej. */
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
  __lo_bss = ALIGN(32);
  /* Duze tablice silnika (podniesione limity: visplanes, openings, drawsegs, vissprites)
   * w dawnym obszarze danych fabrycznego programu 0x20380000..0x20400000 (radio jest
   * zatrzymane; tablica MMU lezy pod 0x20000000, a fabryczny restart 0x200780B4 nie
   * uzywa RAM -- VERIFIED_STATIC), zeby glowna sterta (strefa Dooma) byla jak najwieksza. */
  .hibss 0x20380000 (NOLOAD) : {
    __hibss_start = .;
    *(.bss.visplanes .bss.openings .bss.drawsegs .bss.vissprites)
    . = ALIGN(16);
    __hibss_end = .;
  }
  ASSERT(__hibss_end <= 0x20400000, "hibss nie miesci sie przed obrazem DOOM.BIN")
  /* druga sterta (drobne malloc: katalog WAD, muzyka): obszar roboczy GUI fabrycznego
   * programu, nie wyswietlany (test ic705d01); stos 64 KB: 0x209E0000..0x209F0000 */
  __heap2_start = 0x2092D800;
  __heap2_end = 0x209E0000;
  .bss __lo_bss (NOLOAD) : { __bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(4); __bss_end = .; }
  . = ALIGN(16);
  __heap_start = .;
  /* do buforow ekranu 0x208AE000 -- razem z dawna pula DMA 0x2084C000.. (kanaly DMA
   * zatrzymuje program startowy, nasz dzwiek ma bufory w .bss) */
  __heap_end = 0x208AE000;
  /DISCARD/ : { *(.comment) *(.ARM.attributes) }
}
