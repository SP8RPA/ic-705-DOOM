/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
@ ic705d02 (osobny obraz DOOM): okno VDC INFO -- odczyt rejestrow ukladu ekranu VDC5, kopia mem_win.S
@ 2026-11-29: "cos w stylu APRS PREV, tam zmiescisz wiecej danych").
@
@ Kafelek "MEM INFO" na drugiej stronie FUNCTION (pierwszy pusty, element 793) otwiera
@ fabryczne okno 13 (okno pozycji) i rysujemy w nim 7 wierszy z memdiag_line()
@ (research/ft8/c/memdiag.c).  Ta sama droga co APRS LIST/PREV w watku APRS
@ (func_tile.S, key_more.S, dprs_inject.S, popup_list.S -- tam OWNER_REPORTED,
@ ze dziala); tu w osobnych plikach, bez kodu APRS.  Mechanizm (VERIFIED_STATIC w
@ watku APRS, punkty 55-56, 74 STATUS):
@  - dotyk kafelka = klawisz 39 z parametrem 3 ([0x2038042C]) przy stronie
@    [0x203E8500] == 1; fabryka nic z nim nie robi (0x2008848C).  Zamieniamy go na
@    fabryczny powrot FUNCTION (indeks 457 -> klawisz 56) i ustawiamy mem_req;
@  - zegar okna pozycji (0x20048688) czeka, az okno 5/6 (MENU/FUNCTION) sie zamknie
@    (0x200F1078 = numer otwartego/czekajacego okna), i otwiera okno 13: 0x20048420(3);
@  - koniec rysowania okna 13 (0x20188F80): czyscimy tresc (element 1687, kolor 43),
@    odtwarzamy fabryczny powrot (1702) i piszemy wiersze czcionka 14;
@  - fabryczny powrot okna (538 -> 56) zamyka je jak zwykle; zegar widzi, ze okna 13
@    nie ma, i wylacza nasz tryb.  Fabryczny licznik samozamkniecia 0x203808FA
@    zerujemy, dopoki okno jest nasze.
@ Pomiar: przy otwarciu i co 64 przebiegi zegara przy otwartym oknie.
@ Tylko odczyt pamieci fabrycznej.  Nic tu nie nadaje.
    .syntax unified
    .arm

    .equ    F_PREP,     0x201431C8
    .equ    F_FRAME,    0x20144380
    .equ    F_TEXT,     0x2014277C
    .equ    F_IMAGE,    0x2014460C
    .equ    REC,        0x204BD0F8          @ rekord okna 13
    .equ    REC_PREV,   0x204BFC2C          @ jego kopia z poprzedniej klatki
    .equ    REC_LEN,    120

@ ---------------------------------------------------------------- klawisze
    .section .text.hook, "ax"
    .global mem_key_hook
mem_key_hook:                           @ zamiast `bl 0x2007D2C8` pod 0x2007EDAC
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
    ldr     r1, =mem_req
    mov     r2, #1
    str     r2, [r1]
    ldr     r1, =0x204021B8             @ FUNCTION zamykamy fabrycznym powrotem (457 -> 56)
    movw    r2, #457
    strh    r2, [r1]
    mov     r0, #56
8:  pop     {r1, r2, r3}
    ldr     lr, =0x2007EDB0             @ to, co zrobilby fabryczny bl
    ldr     pc, =0x2007D2C8
    .ltorg

@ ---------------------------------------------------------------- kafelek
    .section .text.hook, "ax"
    .global mem_func_hook
mem_func_hook:                          @ zamiast `add sp, sp, #76` pod 0x201383E8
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
    ldr     r0, =txt_mem
    mov     r1, #3
    mov     r2, #33
    mov     r3, r5
    bl      ftext
    ldr     r0, =txt_info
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

@ ---------------------------------------------------------------- zegar okna
    .section .text.hook, "ax"
    .global mem_tick_hook
mem_tick_hook:                          @ zamiast `push {r4-r8, lr}` pod 0x20048688
    push    {r0-r3, r12, lr}
    mrs     r0, apsr
    push    {r0}
    sub     sp, sp, #4                  @ 32 B -- wyrownane do 8 przed C
    ldr     r12, =0x200F1078            @ numer otwartego (albo czekajacego) okna
    blx     r12
    ldr     r1, =mem_req
    ldr     r2, [r1]
    cmp     r2, #0
    beq     10f
    cmp     r0, #5                      @ MENU/FUNCTION jeszcze otwarte: czekamy
    cmpne   r0, #6
    beq     9f
    mov     r2, #0
    str     r2, [r1]
    bl      memdiag_measure
    ldr     r1, =mem_on
    mov     r2, #1
    str     r2, [r1]
    ldr     r1, =mem_sig
    mov     r2, #0
    str     r2, [r1]
    ldr     r1, =mem_ticks
    str     r2, [r1]
    mov     r0, #3                      @ fabryczne otwarcie okna pozycji
    ldr     r12, =0x20048420
    blx     r12
    b       9f
10: ldr     r1, =mem_on
    ldr     r2, [r1]
    cmp     r2, #0
    beq     9f
    cmp     r0, #13
    movne   r2, #0                      @ okna 13 juz nie ma: tryb wylaczony
    strne   r2, [r1]
    bne     9f
    ldr     r1, =0x203808FA             @ licznik samozamkniecia okna
    mov     r2, #0
    strh    r2, [r1]
    ldr     r1, =mem_ticks
    ldr     r2, [r1]
    add     r2, r2, #1
    str     r2, [r1]
    tst     r2, #63
    bne     9f
    bl      memdiag_measure
9:  add     sp, sp, #4
    pop     {r0}
    msr     APSR_nzcvq, r0
    pop     {r0-r3, r12, lr}
    push    {r4, r5, r6, r7, r8, lr}    @ odtworzony rozkaz fabryczny
    ldr     pc, =0x2004868C
    .ltorg

@ ---------------------------------------------------------------- tresc okna
    .section .text.hook, "ax"
    .global mem_draw_hook
mem_draw_hook:                          @ zamiast `add sp, sp, #308` pod 0x20188F80
    push    {r0-r12, lr}                @ 56 B
    mrs     r0, apsr
    push    {r0}
    sub     sp, sp, #4                  @ 64 B
    ldr     r0, =mem_on
    ldr     r0, [r0]
    cmp     r0, #0
    beq     6f
    bl      memdiag_count               @ nowy pomiar -> przerysowanie
    ldr     r1, =mem_sig
    ldr     r2, [r1]
    str     r0, [r1]
    cmp     r0, r2
    bne     31f
    ldr     r0, [sp, #32]               @ r6 fabryki: pelne przerysowanie
    cmp     r0, #0
    bne     31f
    ldr     r0, =REC                    @ fabryka cos narysowala w tej klatce?
    ldr     r1, =REC_PREV
    mov     r2, #0
32: ldrb    r3, [r0, r2]
    ldrb    r12, [r1, r2]
    cmp     r3, r12
    bne     31f
    add     r2, r2, #1
    cmp     r2, #REC_LEN
    blo     32b
    b       6f
31: movw    r1, #1687                   @ cala tresc kolorem tla okna (43)
    mov     r0, #7
    mov     r2, #43
    ldr     r12, =F_PREP
    blx     r12
    bl      back_button
    mov     r4, #0
33: mov     r0, r4
    ldr     r1, =mem_line
    bl      memdiag_line
    cmp     r0, #0
    beq     34f
    mov     r3, r0
    ldr     r2, =mem_line
    mov     r0, #21
    mul     r6, r4, r0
    add     r6, r6, #27                 @ y = 27 + 21k
    mov     r0, #8
    movw    r1, #1687
    mov     r7, #14
    bl      text_at
34: add     r4, r4, #1
    cmp     r4, #7
    blo     33b
6:  add     sp, sp, #4
    pop     {r0}
    msr     APSR_nzcvq, r0
    pop     {r0-r12, lr}
    add     sp, sp, #308                @ odtworzony rozkaz fabryczny
    ldr     pc, =0x20188F84

@ fabryczny przycisk powrotu okna 13 (element 1702), jak 0x20188F14..0x20188F7C
back_button:
    push    {r4, lr}
    sub     sp, sp, #8
    movw    r1, #1702
    mov     r0, #7
    mov     r2, #43
    ldr     r12, =F_PREP
    blx     r12
    mov     r0, #172
    str     r0, [sp]
    mov     r0, #7
    movw    r1, #1702
    mov     r2, #174
    mov     r3, #173
    ldr     r12, =F_FRAME
    blx     r12
    mov     r0, #26
    strh    r0, [sp]
    mov     r0, #11
    strh    r0, [sp, #2]
    mov     r3, sp
    mov     r0, #7
    movw    r1, #1702
    mov     r2, #236
    ldr     r12, =0x201421E8
    blx     r12
    add     sp, sp, #8
    pop     {r4, pc}

@ text_at: r1 = element, r2 = napis, r3 = dlugosc, r0 = x, r6 = y, r7 = czcionka
text_at:
    push    {r4, r7, lr}
    sub     sp, sp, #36
    strh    r0, [sp, #24]
    strh    r6, [sp, #26]
    mov     r0, #1
    str     r0, [sp]
    str     r7, [sp, #4]
    mov     r0, #15
    str     r0, [sp, #8]
    add     r0, sp, #24
    str     r0, [sp, #12]
    mov     r0, #0
    str     r0, [sp, #16]
    str     r0, [sp, #20]
    mov     r0, #7
    ldr     r12, =F_TEXT
    blx     r12
    add     sp, sp, #36
    pop     {r4, r7, pc}
    .ltorg

    .section .data.hook, "aw"
    .align 2
    .global mem_req, mem_on
mem_req:    .word   0                   @ 1 = otworz okno przy najblizszym przebiegu zegara
mem_on:     .word   0                   @ 1 = okno 13 pokazuje analize pamieci
mem_sig:    .word   0                   @ numer pomiaru narysowanego w oknie
mem_ticks:  .word   0
mem_line:   .space  64
txt_mem:    .ascii  "VDC"
txt_info:   .ascii  "INFO"
    .align 2
