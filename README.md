# IC-705 DOOM

**Modified firmware by SP8RPA**

Doom (Freedoom) na radiu Icom IC-705. 😎📻
*Doom (Freedoom) on an Icom IC-705 transceiver.*

> ## ⚠ UWAGA / WARNING
> - Nieoficjalne oprogramowanie, sprawdzone **tylko na wersji E** radia (firmware 1.40).
> - Wgranie go **może uszkodzić radio**.
> - **Autor nie ponosi odpowiedzialności za żadne uszkodzenia.** Robisz to na własną odpowiedzialność.
>
> - *Unofficial software, tested **only on the E version** of the radio (firmware 1.40).*
> - *Flashing it **may damage your radio**.*
> - ***The author accepts no responsibility for any damage.** You do it at your own risk.*

## ▶ Strona / Web page: **https://sp8rpa.github.io/ic-705-DOOM/**

Na stronie wybierasz oryginalny plik firmware Icom **705E140** (IC-705 1.40, Europa/USA), a ona
w Twojej przeglądarce dopisuje do niego kafelek DOOM i zwraca gotowy plik do wgrania. Tam też jest
`DOOM.BIN`, opis karty SD, sterowanie i ostrzeżenia.
*On the page you choose the original Icom **705E140** firmware file; your browser adds the DOOM tile
and gives you a file to flash. The page also has `DOOM.BIN`, the SD card layout, the controls and
the warnings.*


## Przed grą / Before playing

Ustaw **głośność (AF)** — w trakcie gry nie da się jej zmienić. Odbiornik pracuje dalej podczas
gry: ustaw tryb **FM**, **SQL** do oporu w prawo, **wolną częstotliwość**. Nie naciskaj PTT.
*Set the **volume (AF)** — it cannot be changed during the game. The receiver keeps running while
you play: set **FM**, **SQL** fully clockwise, a **free frequency**. Do not press PTT.*

## Repo

| | |
|---|---|
| `docs/` | strona (GitHub Pages): `index.html`, `patcher.js`, łatka `patch-e140.json`, `DOOM.BIN` |
| `firmware/` | kod dopisywany do firmware: kafelek + program startowy, napis na ekranie startowym; `build_patch.py` buduje łatkę |
| `src/` | gra dla radia (`build.sh arm` → `DOOM.BIN`, `build.sh host` / `host32` → symulacja na PC) |
| `patches/`, `scripts/` | nasze poprawki silnika doomgeneric i skrypt, który go pobiera |
| `HARDWARE.md` | co ustaliliśmy o sprzęcie IC-705 |

Budowanie / building (Linux, `clang`, `ld.lld`, `python3`):

```sh
./scripts/get_doomgeneric.sh && (cd src && ./build.sh arm)   # DOOM.BIN
python3 firmware/build_patch.py                              # docs/patch-e140.json
```

Repo nie zawiera firmware Icom ani pliku gry. / *No Icom firmware and no game data here.*

## Licencja / Licence

**GPL-3.0-or-later** z dodatkowym warunkiem (7(b)): każda kopia i przeróbka musi zachować napis
**„Modified firmware by SP8RPA”** — w plikach, w opisie i na ekranie startowym radia.
Szczegóły: `LICENSE`, `ADDITIONAL_TERMS.md`, `NOTICE.md`.
Doom® jest znakiem towarowym id Software; projekt nie jest powiązany z id Software ani z Icom.

73 de SP8RPA
