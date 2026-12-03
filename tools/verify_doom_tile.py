#!/usr/bin/env python3
# IC-705 DOOM -- Modified firmware by SP8RPA
# Copyright (C) 2026 SP8RPA
# SPDX-License-Identifier: GPL-3.0-or-later (with an additional term under section 7(b), see ADDITIONAL_TERMS.md)
"""Piny obrazu DOOM (ic705d01): fabryczne slowa pod zaczepami, cel restartu,
tablica obszarow ekranu.  Tylko odczyt fabrycznego main.bin."""
import hashlib, struct, sys
B = 0x20005000
SHA = "3df33f33de9b2754a86cc61608334e61364e409f5a8ce905f0fac0e42afd3b3c"
d = open(sys.argv[1], "rb").read()
w = lambda a: struct.unpack_from("<I", d, a - B)[0]
pins = [
    ("sha256 obrazu", hashlib.sha256(d).hexdigest() == SHA),
    ("0x2007EDAC = bl 0x2007D2C8 (dyspozytor klawiszy)", w(0x2007EDAC) == 0xEBFFF945),
    ("0x201383E8 = add sp,sp,#76 (koniec rysowania FUNCTION)", w(0x201383E8) == 0xE28DD04C),
    ("0x200780B4 = mrs r0,apsr (poczatek restartu)", w(0x200780B4) == 0xE10F0000),
    ("0x200780BC = cpsid i", w(0x200780BC) == 0xF10C0080),
    ("0x200780C0 = ldr r0,=0xFCFE0000 (watchdog)", w(0x200780C0) == 0xE59F099C and w(0x20078A64) == 0xFCFE0000),
    ("0x2032BD18 = obszar 0x209B3780, 480x272", w(0x2032BD18) == 0x209B3780 and w(0x2032BD1C) == 0x011001E0),
    ("koniec obszaru = koniec RAM 0x209F3380", 0x209B3780 + 480 * 272 * 2 == 0x209F3380),
]
bad = [n for n, ok in pins if not ok]
for n, ok in pins: print(("OK  " if ok else "FAIL") + " " + n)
print("WYNIK: VERIFIED_STATIC" if not bad else "WYNIK: FAIL")
sys.exit(1 if bad else 0)
