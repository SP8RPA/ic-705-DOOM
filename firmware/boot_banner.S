/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root.
 *
 * Napis "Modified firmware by SP8RPA" na pierwszym ekranie po wlaczeniu radia.
 * Ta sama droga, ktora 24.11.2026 zadzialala na radiu (candidate_boot_banner.dat,
 * OWNER_REPORTED "jest dziala"), przepisana jako zaczep buildera obrazow:
 *
 *   0x20164790  bl 0x2014288C        fabryczny tekst na tym ekranie (zostaje)
 *   0x20164794  ldr r1,=0x204BD240   <- tu skok do doom_banner_hook
 *   0x20164798  mov r2,#32
 *   0x2016479C  ldr r0,=0x204BFD74
 *   0x201647A0  blx 0x202C9034       memmove(0x204BFD74, 0x204BD240, 32)
 *   0x201647A4  add sp,sp,#84        <- tu wracamy
 *
 * Rysujemy nasza linie ta sama fabryczna funkcja tekstu (0x2014288C), z kolorem
 * z fabrycznej funkcji stylu (0x20164274), potem odtwarzamy przesuniety memmove.
 * Rejestrow nie odkladamy: fabryczna funkcja konczy sie `pop {...,pc}`, a r0-r3/r12
 * sa martwe po memmove, ktory sami wykonujemy (jak w sprawdzonym kandydacie). */
    .syntax unified
    .arm

    .equ    F_STYLE,    0x20164274
    .equ    F_TEXT,     0x2014288C
    .equ    F_MEMMOVE,  0x202C9035          @ Thumb (bit 0 = 1)

    .section .text.hook, "ax"
    .global doom_banner_hook
doom_banner_hook:
    movw    r1, #0xD247
    movt    r1, #0x204B
    ldrb    r1, [r1]                        @ biezacy styl ekranu
    mvn     r0, #0
    ldr     r12, =F_STYLE
    blx     r12                             @ r0 = kolor tekstu
    mov     r1, #1
    str     r1, [sp]
    mov     r1, #12
    str     r1, [sp, #4]
    str     r0, [sp, #8]
    ldr     r1, =banner_pos
    str     r1, [sp, #12]
    mov     r1, #0
    str     r1, [sp, #16]
    str     r1, [sp, #20]
    ldr     r2, =banner_text
    mov     r3, #28                         @ dlugosc napisu z zerem na koncu (27 + 1)
    movw    r1, #1874
    mov     r0, #18
    ldr     r12, =F_TEXT
    blx     r12
    ldr     r1, =0x204BD240                 @ odtworzony rozkaz fabryczny (zrodlo memmove)
    mov     r2, #32
    ldr     r0, =0x204BFD74
    ldr     r12, =F_MEMMOVE
    blx     r12
    ldr     pc, =0x201647A4
    .ltorg

    .section .rodata.banner, "a"
    .balign 4
banner_pos:
    .short  8                               @ x
    .short  20                              @ y
banner_text:
    .asciz  "Modified firmware by SP8RPA"
banner_end:
    .balign 4
