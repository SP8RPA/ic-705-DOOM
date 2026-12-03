#!/bin/sh
# IC-705 DOOM -- Modified firmware by SP8RPA
# Copyright (C) 2026 SP8RPA
# SPDX-License-Identifier: GPL-3.0-or-later (with an additional term under section 7(b), see ADDITIONAL_TERMS.md)
# Budowanie Dooma dla IC-705 i programow testowych (bez glibc i libgcc, clang + ld.lld).
#   ./build.sh arm              -> DOOM.BIN dla radia (do folderu DOOM na karcie SD)
#   ./build.sh host [title]     -> wersja na komputer (x86-64 Linux) z emulowana karta
#   ./build.sh host32           -> to samo w 32 bitach: zuzycie pamieci jak na radiu
#   ./build.sh test PLIK.c      -> program testowy jako DOOM.BIN (np. inputtest4.c, audiotest.c)
# Wymaga zrodel silnika z doomgeneric z nasza latka -- pobiera je ../scripts/get_doomgeneric.sh:
#   ../scripts/get_doomgeneric.sh && ./build.sh arm
# Muzyka: kopie plikow chocolate-doom (commit a2dfd51f, GPL-2.0+) w music/, zmiany opisane tam.
set -e
P=$(cd "$(dirname "$0")" && pwd)
DG=${DOOMGENERIC:-$P/../third_party/doomgeneric/doomgeneric}
O=${OUT:-/tmp/ic705doom-$1}
RES=$(clang -print-resource-dir)/include
mkdir -p "$O"; rm -f "$O"/*.o
mode=$1
case "$mode" in
arm|test)
  CF="--target=armv7a-none-eabihf -mcpu=cortex-a9 -mfpu=vfpv3-d16 -mfloat-abi=hard -marm -O2 -w -ffreestanding -nostdinc -isystem $P/include -isystem $RES -fno-builtin-printf -ffunction-sections -fdata-sections -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -DCMAP256 -DFEATURE_SOUND -DIC705 -I$P -I$O/engine" ;;
host|host32)
  [ "$mode" = host32 ] && M32=-m32 || M32=
  CF="$M32 -O2 -g -w -ffreestanding -nostdinc -isystem $P/include -isystem $RES -fno-stack-protector -fno-pic -mno-red-zone -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -DCMAP256 -DFEATURE_SOUND -DIC705 -DIC_HOST -I$P -I$O/engine"
  [ "$2" = title ] && CF="$CF -DIC_HOST_TITLE" ;;
*) echo "uzycie: $0 arm | host [title] | test PLIK.c"; exit 1 ;;
esac
if [ "$mode" = test ]; then
  for f in libc.c sd.c fat.c console.c plat_ic705.c arm_rt.c "$2"; do clang $CF -c "$P/$f" -o "$O/$(basename ${f%.c}).o"; done
else
  # silnik z doomgeneric BEZ doomgeneric.c/.h (zastapione naszymi dg_core.c i doomgeneric.h,
  # zeby calosc mogla byc na GPL-3.0-or-later -- patrz NOTICE.md)
  SRCS=$(grep '^SRC_DOOM' "$DG/Makefile" | sed 's/SRC_DOOM = //; s/doomgeneric_xlib.o//; s/doomgeneric.o//; s/\.o/.c/g')
  E="$O/engine"; rm -rf "$E"; mkdir -p "$E"
  for f in $SRCS mus2mid.c; do cp "$DG/$f" "$E/"; done
  cp "$DG"/*.h "$E/"; rm -f "$E/doomgeneric.h"
  for f in $SRCS; do clang $CF -c "$E/$f" -o "$O/dg_${f%.c}.o"; done
  clang $CF -c "$E/mus2mid.c" -o "$O/mu_mus2mid.o"
  for f in opl.c dbopl.c opl_queue.c opl_ic705.c midifile.c i_oplmusic.c memfile.c; do
    clang $CF -include "$P/music/compat.h" -I"$P/music" -c "$P/music/$f" -o "$O/mu_${f%.c}.o"; done
  COMMON="libc.c sd.c fat.c console.c dg_core.c doomgeneric_ic705.c sound_ic705.c"
  if [ "$mode" = arm ]; then PL="plat_ic705.c arm_rt.c input_ic705.c"; else PL="plat_host.c"; fi
  for f in $COMMON $PL; do clang $CF -c "$P/$f" -o "$O/p_${f%.c}.o"; done
fi
if [ "$mode" = host ] || [ "$mode" = host32 ]; then
  clang $M32 -static -nostdlib -fno-pic "$O"/*.o -o "$O/doom_host"; echo "zbudowane: $O/doom_host (uruchom: doom_host obraz_karty.img, wyniki w host_out/)"; exit 0
fi
clang $CF -c "$P/crt0.S" -o "$O/p_crt0.o"
ld.lld -T "$P/link.ld" --gc-sections -o "$O/doom.elf" "$O"/*.o
llvm-objcopy -O binary "$O/doom.elf" "$O/DOOM.BIN"
python3 -I - "$O/DOOM.BIN" <<'PY'
import sys,struct,zlib
p=sys.argv[1];b=bytearray(open(p,'rb').read())
assert b[4:13]==b'IC705DOOM', 'brak znacznika'
assert struct.unpack_from('<I',b,16)[0]==len(b), 'dlugosc'
crc=zlib.crc32(bytes(b[24:]))&0xffffffff
struct.pack_into('<I',b,20,crc); open(p,'wb').write(b)
print(f'{p}: {len(b)} B, CRC32 {crc:08X}')
PY
