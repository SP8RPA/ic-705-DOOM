/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
@ ic705d01 (osobny obraz "DOOM", bez APRS i FT8): kafelek DOOM/TEST na drugiej
@ stronie FUNCTION (pierwszy pusty, element 793 -- ten sam co MEM INFO w ic705f02).
@ Dotkniecie kafelka = klawisz 39 z parametrem 3 przy stronie 1; fabryka nic z nim
@ nie robi.  Zamiast tego wolamy doom_takeover() (doomtest.c), ktore NIE WRACA:
@ wylacza przerwania, rysuje na calym ekranie paski testowe i po chwili restartuje
@ radio fabryczna funkcja restartu.  Nic tu nie nadaje.
@ Kod kafelka i klawisza skopiowany z research/candidate/mem_win.S (OWNER_REPORTED,
@ ze dziala na radiu w ic705f02/f03).
    .syntax unified
    .arm

    .equ    F_PREP,     0x201431C8
    .equ    F_FRAME,    0x20144380
    .equ    F_TEXT,     0x2014277C
    .equ    F_IMAGE,    0x2014460C

@ ---------------------------------------------------------------- klawisze
    .section .text.hook, "ax"
    .global doom_key_hook
doom_key_hook:                          @ zamiast `bl 0x2007D2C8` pod 0x2007EDAC
    push    {r1, r2, r3}
    cmp     r0, #39                     @ kafelek FUNCTION
    bne     8f
    ldr     r1, =0x203E8500             @ strona FUNCTION, 1 = druga
    ldrb    r2, [r1]
    cmp     r2, #1
    bne     8f
    ldr     r1, =0x2038042C             @ numer kafelka 0..9
    ldrb    r2, [r1]
    cmp     r2, #3                      @ pierwszy pusty = element 793
    bne     8f
    ldr     r1, =doom_state
    mov     r2, #1
    str     r2, [r1]
    bl      doom_takeover               @ nie wraca
8:  pop     {r1, r2, r3}
    ldr     lr, =0x2007EDB0             @ to, co zrobilby fabryczny bl
    ldr     pc, =0x2007D2C8
    .ltorg

@ ---------------------------------------------------------------- kafelek
    .section .text.hook, "ax"
    .global doom_func_hook
doom_func_hook:                         @ zamiast `add sp, sp, #76` pod 0x201383E8
    push    {r0-r12, lr}
    mrs     r0, apsr
    push    {r0}
    sub     sp, sp, #4
    ldrb    r0, [r4, #53]               @ r4 = stan FUNCTION 0x204BD240, strona
    cmp     r0, #2
    bne     9f
    cmp     r6, #0                      @ jak fabryczna petla pustych kafelkow
    bne     1f
    ldrb    r0, [r4, #54]
    ldrb    r1, [r5, #54]
    cmp     r0, r1
    beq     9f
1:  movw    r5, #793
    mov     r0, #18
    mov     r1, r5
    mov     r2, #12
    ldr     r12, =F_PREP
    blx     r12
    sub     sp, sp, #8
    movw    r0, #431                    @ ramka zwyklego kafelka: 430/429/431
    str     r0, [sp]
    mov     r0, #18
    mov     r1, r5
    movw    r2, #430
    movw    r3, #429
    ldr     r12, =F_FRAME
    blx     r12
    add     sp, sp, #8
    ldr     r0, =doom_text
    mov     r1, #4
    mov     r2, #33
    mov     r3, r5
    bl      ftext
    ldr     r0, =doom_text2
    mov     r1, #4
    mov     r2, #68
    mov     r3, r5
    bl      ftext
    ldrb    r0, [r4, #54]               @ kursor na tym kafelku (4 + 0)
    cmp     r0, #4
    bne     9f
    mov     r0, #18
    mov     r1, r5
    mov     r2, #243
    ldr     r12, =F_IMAGE
    blx     r12
9:  add     sp, sp, #4
    pop     {r0}
    msr     APSR_nzcvq, r0
    pop     {r0-r12, lr}
    add     sp, sp, #76                 @ odtworzony rozkaz fabryczny
    ldr     pc, =0x201383EC

@ ftext: r0 = napis, r1 = dlugosc, r2 = y, r3 = element (jak fabryczny "TUNER").
ftext:
    push    {r4, lr}
    mov     r4, r3
    sub     sp, sp, #32
    mov     r3, #45
    strh    r3, [sp, #24]
    strh    r2, [sp, #26]
    mov     r2, r0
    mov     r3, r1
    mov     r0, #1
    str     r0, [sp]
    str     r0, [sp, #16]
    mov     r0, #17
    str     r0, [sp, #4]
    mov     r0, #15
    str     r0, [sp, #8]
    add     r0, sp, #24
    str     r0, [sp, #12]
    mov     r0, #0
    str     r0, [sp, #20]
    mov     r0, #18
    mov     r1, r4
    ldr     r12, =F_TEXT
    blx     r12
    add     sp, sp, #32
    pop     {r4, pc}
    .ltorg

    .section .data.hook, "aw"
    .align 2
    .global doom_state
doom_state: .word   0                   @ 1 = kafelek nacisniety (przejecie)
doom_text:  .ascii  "DOOM"
doom_text2: .ascii  "PLAY"
    .align 2
