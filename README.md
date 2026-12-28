# IC-705 DOOM

**Modified firmware by SP8RPA**

**[☕ Support my projects on Ko-fi · Wesprzyj moje projekty](https://ko-fi.com/sp8rpa)**

Doom (Freedoom) on an Icom IC-705 transceiver. 😎📻
*Doom (Freedoom) na radiu Icom IC-705.*

▶ **Video / Film:** https://www.youtube.com/watch?v=LD2GZp643N8

> ## ⚠ WARNING / UWAGA
> - Unofficial software, tested **only on the E version** of the radio (firmware 1.40).
> - Flashing it **may damage your radio**.
> - **The author accepts no responsibility for any damage.** You do it at your own risk.
>
> - *Nieoficjalne oprogramowanie, sprawdzone **tylko na wersji E** radia (firmware 1.40).*
> - *Wgranie go **może uszkodzić radio**.*
> - ***Autor nie ponosi odpowiedzialności za żadne uszkodzenia.** Robisz to na własną odpowiedzialność.*

## ▶ Web page / Strona: **https://sp8rpa.github.io/ic-705-DOOM/**

On the page you choose the original Icom **705E140** firmware file (IC-705 1.40); your browser adds
the DOOM tile and gives you a file to flash. The page also has `DOOM.BIN`, the SD card layout and
the controls.
*Na stronie wybierasz oryginalny plik Icom **705E140**; przeglądarka dopisuje kafelek DOOM i zwraca
plik do wgrania. Tam też jest `DOOM.BIN`, opis karty SD i sterowanie.*

## Before playing / Przed grą

Set the **volume (AF)** — it cannot be changed during the game. The receiver keeps running while
you play: set **FM**, **SQL** fully clockwise, a **free frequency**. Do not press PTT.
*Ustaw **głośność (AF)** — w trakcie gry nie da się jej zmienić. Odbiornik pracuje dalej: tryb
**FM**, **SQL** do oporu w prawo, **wolna częstotliwość**. Nie naciskaj PTT.*

## Repository

| | |
|---|---|
| `docs/` | the web page (GitHub Pages): `index.html`, `patcher.js`, patch `patch-e140.json`, `DOOM.BIN` |
| `firmware/` | code added to the firmware: DOOM tile + loader, start-up screen text; `build_patch.py` builds the patch |
| `src/` | the game for the radio (`build.sh arm` → `DOOM.BIN`, `build.sh host` / `host32` → PC simulation) |
| `patches/`, `scripts/` | our changes to the doomgeneric engine and the script that fetches it |
| `HARDWARE.md` | what we found out about the IC-705 hardware (Polish) |

Building (Linux, `clang`, `ld.lld`, `python3`):

```sh
./scripts/get_doomgeneric.sh && (cd src && ./build.sh arm)   # DOOM.BIN
python3 firmware/build_patch.py                              # docs/patch-e140.json
```

No Icom firmware and no game data in this repository. / *Repo nie zawiera firmware Icom ani pliku gry.*

## Licence / Licencja

**GPL-3.0-or-later** with an additional term (7(b)): every copy and modified version must keep the
attribution **"Modified firmware by SP8RPA"** — in the files, the documentation and on the radio's
start-up screen. See `LICENSE`, `ADDITIONAL_TERMS.md`, `NOTICE.md`.
Doom® is a trademark of id Software; this project is not affiliated with id Software or Icom.

73 de SP8RPA
