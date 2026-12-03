#!/usr/bin/env python3
# IC-705 DOOM -- Modified firmware by SP8RPA
# Copyright (C) 2026 SP8RPA
# SPDX-License-Identifier: GPL-3.0-or-later (with an additional term under section 7(b), see ADDITIONAL_TERMS.md)
"""Buduje łatkę firmware dla strony (docs/index.html) -- bez pliku firmware Icom.

Łatka to wyłącznie NASZ kod:
  * kafelek DOOM w menu FUNCTION + program startowy, który czyta DOOM/DOOM.BIN z karty,
  * napis "Modified firmware by SP8RPA" na ekranie startowym radia,
  * trzy rozkazy skoku (b) w miejscach zaczepu, liczone z adresów naszego kodu.
Kod dopisujemy za końcem fabrycznego obrazu E1.40 (0x20369DDC). Strona sama dekoduje
plik użytkownika (705E140.dat z witryny Icom), nakłada łatkę i koduje go z powrotem.

Wynik: docs/patch-e140.json.  Opcja --output-sha256 HEX: suma pliku wynikowego
sprawdzonego na radiu (strona odrzuci inny wynik).  Wymaga: clang, ld.lld, llvm-objcopy, llvm-readelf, llvm-nm.
"""
import base64, hashlib, json, struct, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASE = 0x20005000
IMG_END = 0x20369DDC                      # koniec fabrycznego obrazu E1.40 (długość 3 558 876 B)
STOCK_DAT_SHA256 = "132383f8388641d02d0fadaccf9878d01a1960fa77a028328f0eb33dcfbc147b"  # 705E140.dat
SRCS = ["firmware/doom_tile.S", "firmware/boot_banner.S", "src/loader.c", "src/sd.c", "src/fat.c",
        "src/console.c", "src/plat_ic705.c", "firmware/aeabi_div.c"]
HOOKS = [(0x2007EDAC, "doom_key_hook"),     # wciśnięcie klawisza (otwiera stronę z kafelkiem)
         (0x201383E8, "doom_func_hook"),    # rysowanie kafelków FUNCTION (kafelek DOOM)
         (0x20164794, "doom_banner_hook")]  # ekran startowy radia (napis)
CFLAGS = ["-O2", "-ffreestanding", "-fno-builtin", "-nostdlib", "-fno-common", "-Wall", "-Werror",
          "-isystem", str(ROOT / "src/include"), "-I", str(ROOT / "src"), "-fno-zero-initialized-in-bss"]
LDS = """ENTRY(doom_key_hook)
SECTIONS {{
  . = 0x{load:08X};
  .all : {{
    *(.text.hook)
    *(.text .text.*)
    *(.rodata .rodata.*)
    . = ALIGN(4);
    *(.data .data.*)
    . = ALIGN(4);
  }} =0x00000000
  .bss (NOLOAD) : {{ *(.bss .bss.*) *(COMMON) }}
  /DISCARD/ : {{ *(.ARM.exidx*) *(.comment) *(.note*) }}
}}
"""


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"błąd: {' '.join(cmd)}\n{r.stdout}{r.stderr}")
    return r.stdout


def main():
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        objs = []
        for i, s in enumerate(SRCS):
            o = t / f"o{i}.o"
            run(["clang", "--target=armv7a-none-eabi", "-mfloat-abi=soft", "-marm",
                 *(CFLAGS if s.endswith(".c") else []), "-c", str(ROOT / s), "-o", str(o)])
            objs.append(str(o))
        (t / "p.ld").write_text(LDS.format(load=IMG_END))
        run(["ld.lld", "-T", str(t / "p.ld"), *objs, "-o", str(t / "p.elf")])
        run(["llvm-objcopy", "-O", "binary", "--only-section=.all", str(t / "p.elf"), str(t / "p.bin")])
        payload = (t / "p.bin").read_bytes()
        vma = bss = None
        for line in run(["llvm-readelf", "-S", str(t / "p.elf")]).splitlines():
            if "] .all" in line:
                vma = int(line.split()[4], 16)
            if "] .bss" in line:
                bss = int(line.split()[5], 16)
        syms = {p[2]: int(p[0], 16) for p in (l.split() for l in run(["llvm-nm", str(t / "p.elf")]).splitlines()) if len(p) == 3}
    if bss:
        sys.exit("błąd: .bss musi być puste (fabryka nie zeruje naszej pamięci)")
    pad = vma - IMG_END
    if not 0 <= pad < 16:
        sys.exit(f"błąd: linker postawił kod pod 0x{vma:08X}")
    words = []
    for site, sym in HOOKS:
        off = (syms[sym] - (site + 8)) // 4
        words.append({"addr": site, "word": 0xEA000000 | (off & 0xFFFFFF), "what": sym})
    append = b"\x00" * pad + payload
    out = {
        "name": "IC-705 DOOM (Modified firmware by SP8RPA)",
        "input": {"file": "705E140.dat", "sha256": STOCK_DAT_SHA256, "image_len": IMG_END - BASE},
        "base": BASE,
        "words": words,
        "append_at": IMG_END,
        "append_b64": base64.b64encode(append).decode(),
        "append_sha256": hashlib.sha256(append).hexdigest(),
        "output_name": "705EDOOM.dat",
    }
    if len(sys.argv) > 2 and sys.argv[1] == "--output-sha256":
        out["output_sha256"] = sys.argv[2]   # wynik sprawdzony na radiu (strona porównuje)
    dst = ROOT / "docs" / "patch-e140.json"
    dst.write_text(json.dumps(out, indent=1) + "\n")
    print(f"{dst.relative_to(ROOT)}: {len(append)} B kodu, zaczepy: "
          + ", ".join(f"0x{w['addr']:08X}={w['word']:08X}" for w in words))


if __name__ == "__main__":
    main()
