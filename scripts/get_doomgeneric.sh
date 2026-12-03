#!/bin/sh
# IC-705 DOOM -- Modified firmware by SP8RPA
# Copyright (C) 2026 SP8RPA
# SPDX-License-Identifier: GPL-3.0-or-later (with an additional term under section 7(b), see ADDITIONAL_TERMS.md)
#
# Pobiera silnik Dooma z doomgeneric (GPL-2.0-or-later) w ustalonej wersji i naklada nasza latke.
set -e
R=$(cd "$(dirname "$0")/.." && pwd)
T="$R/third_party/doomgeneric"
if [ ! -d "$T/.git" ]; then
  git clone https://github.com/ozkl/doomgeneric "$T"
fi
git -C "$T" checkout -q e257a095
git -C "$T" checkout -q -- .
git -C "$T" apply "$R/patches/doomgeneric.patch"
echo "gotowe: $T (doomgeneric e257a095 + patches/doomgeneric.patch)"
