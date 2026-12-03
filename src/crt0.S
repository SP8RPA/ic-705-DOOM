/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
@ DOOM.BIN: poczatek programu, ladowany przez program startowy z obrazu ic705d05
@ pod 0x20400000 i wywolywany przy wylaczonych przerwaniach, w trybie SYS.
    .syntax unified
    .arm
    .section .text.start, "ax"
    .global _start
_start:
    b       1f
    .ascii  "IC705DOOM"                 @ znacznik sprawdzany przez program startowy
    .byte   0, 0, 0
    .word   __image_end - _start        @ dlugosc pliku (sprawdzana)
    .word   0                           @ CRC32 reszty pliku -- wpisywane po zbudowaniu
1:  cpsid   if
    ldr     sp, =0x209F0000             @ wlasny stos (obszar wolny po zatrzymaniu radia)
    @ stosy trybow wyjatkow (fabryczne leza w pamieci, ktora teraz bierze Doom)
    cps     #0x17                       @ ABT
    ldr     sp, =0x209FC000
    cps     #0x1B                       @ UND
    ldr     sp, =0x209FA000
    cps     #0x1F                       @ z powrotem SYS
    @ SCTLR: bez kontroli wyrownania (A=0), wektory niskie (V=0) -> nasz VBAR
    mrc     p15, 0, r0, c1, c0, 0
    bic     r0, r0, #(1 << 1)
    bic     r0, r0, #(1 << 13)
    mcr     p15, 0, r0, c1, c0, 0
    ldr     r0, =ic_vectors
    mcr     p15, 0, r0, c12, c0, 0
    isb
    @ koprocesor zmiennoprzecinkowy: dostep do cp10/cp11 i wlaczenie (fabryka go uzywa)
    mrc     p15, 0, r0, c1, c0, 2
    orr     r0, r0, #(0xF << 20)
    mcr     p15, 0, r0, c1, c0, 2
    isb
    mov     r0, #0x40000000
    vmsr    fpexc, r0
    @ zerowanie .bss
    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
2:  cmp     r0, r1
    strlo   r2, [r0], #4
    blo     2b
    @ zerowanie .hibss (duze tablice silnika w wolnym obszarze GUI, link.ld)
    ldr     r0, =__hibss_start
    ldr     r1, =__hibss_end
4:  cmp     r0, r1
    strlo   r2, [r0], #4
    blo     4b
    bl      plat_hw_init
    bl      ic_main
3:  b       3b
    .ltorg

@ ---- wlasne wektory: kazdy blad procesora -> opis na ekranie i restart radia
    .balign 32
ic_vectors:
    b       v_reset
    b       v_und
    b       v_svc
    b       v_pabt
    b       v_dabt
    b       v_unused
    b       v_irq
    b       v_fiq
v_reset: mov r0, #0
    b       v_common
v_und:  mov r0, #1
    b       v_common
v_svc:  mov r0, #2
    b       v_common
v_pabt: mov r0, #3
    b       v_common
v_dabt: mov r0, #4
    b       v_common
v_unused: mov r0, #5
    b       v_common
v_irq:  mov r0, #6
    b       v_common
v_fiq:  mov r0, #7
v_common:
    mov     r1, lr
    mrc     p15, 0, r2, c6, c0, 0       @ DFAR
    mrc     p15, 0, r3, c5, c0, 0       @ DFSR
    cpsid   if
    bl      ic_fault                    @ nie wraca
4:  b       4b
