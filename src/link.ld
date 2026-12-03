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
  /* Tablica visplanes (podniesiony limit 256) w pelnoekranowym buforze roboczym GUI
   * fabrycznego programu 0x209B3780.. -- jedyny z tych obszarow sprawdzony na radiu
   * (ic705d01: zapis calego ekranu tam nic nie pokazal ani nie zepsul).
   * Wersja 0.5 brala tez 0x20380000.., pule DMA 0x2084C000.. i obszar GUI 0x2092D800..:
   * na radiu ekran zapelnial sie smieciami (OWNER_REPORTED 03.12, zdjecie 17546) --
   * ktorys z nich jest jeszcze uzywany przez sprzet, wiec wrocily do nieuzywanych. */
  .hibss 0x209B3780 (NOLOAD) : {
    __hibss_start = .;
    *(.bss.visplanes)
    . = ALIGN(16);
    __hibss_end = .;
  }
  ASSERT(__hibss_end <= 0x209E0000, "visplanes nie mieszcza sie przed stosem")
  __heap2_start = 0;                    /* bez drugiej sterty */
  __heap2_end = 0;
  .bss __lo_bss (NOLOAD) : { __bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(4); __bss_end = .; }
  . = ALIGN(16);
  __heap_start = .;
  /* do puli DMA 0x2084C000 (jak w wersjach do 0.4, sprawdzone na radiu) */
  __heap_end = 0x2084C000;
  /DISCARD/ : { *(.comment) *(.ARM.attributes) }
}
