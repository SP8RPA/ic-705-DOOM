# IC-705 DOOM

**Modified firmware by SP8RPA**

Doom na radiu krótkofalarskim Icom IC-705. Tak, naprawdę. 😎📻
*Doom on an Icom IC-705 amateur radio transceiver. Yes, really.*

Gra (Freedoom) startuje z kafelka DOOM w menu FUNCTION radia i wczytuje się z karty SD.
Gałka strojenia obraca, pokrętła PBT i MULTI służą do chodzenia, przyciski radia do strzelania,
otwierania drzwi i menu, dźwięk leci z głośnika radia. Działa ok. 60 klatek na sekundę.
Gra nie steruje nadajnikiem. Uwaga: **odbiornik pracuje dalej** — odbierany sygnał słychać w głośniku
razem z grą (wyciszenie w przygotowaniu). Wyjście z gry restartuje radio do normalnej pracy.

*The game (Freedoom) starts from a DOOM tile in the radio's FUNCTION menu and loads from the SD
card. The tuning dial turns, PBT and MULTI move, the radio's buttons fire, use and open the menu,
and sound comes from the radio's speaker, at about 60 fps. The game does not control the transmitter.
Note: the receiver keeps running, so received audio is heard together with the game (muting is being
worked on). Leaving the game restarts the radio into normal operation.*

## Stan / Status

| Element | Stan |
|---|---|
| Ekran, karta SD, start gry | działa na radiu |
| Klawisze i pokrętła | działa na radiu |
| Efekty dźwiękowe i muzyka | działa na radiu |
| Duże mapy Freedoom (podniesione limity silnika) | działa na radiu (wersja 0.6) |
| Wyciszenie odbiornika na czas gry | nie będzie w programie — patrz „Przed grą” niżej |
| Dotyk | jeszcze nie |
| Publiczne narzędzie do nałożenia zmian na własny plik firmware | w przygotowaniu |

To projekt hobbystyczny i eksperymentalny. Na razie **nie ma tu instrukcji wgrywania** — zmienione
firmware to ryzyko dla radia i robisz to wyłącznie na własną odpowiedzialność.
*Hobby, experimental project. There are no flashing instructions yet; modified firmware is at your
own risk.*

## Przed grą / Before playing

Gra zatrzymuje tylko główny procesor radia; **odbiornik pracuje dalej** i to, co odbiera, słychać
w głośniku razem z grą. Żeby było cicho, przed uruchomieniem gry ustaw:

1. tryb **FM**,
2. **SQL** (blokada szumów) skręcony do oporu w prawo,
3. **wolną częstotliwość** (bez żadnej stacji).

*The game stops only the radio's main processor; the **receiver keeps running** and its audio is
heard together with the game. For silence, before starting the game set: **FM** mode, **SQL** fully
clockwise, and a **free frequency** with no station on it.*

Nie naciskaj PTT podczas gry. / *Do not press PTT while playing.*

## Co jest w repo / Contents

- `src/` — program gry dla radia: start z karty SD, ekran, sterowanie, dźwięk, muzyka, własna
  mini-biblioteka C; `src/build.sh` buduje `DOOM.BIN` (folder `DOOM` na karcie SD), wersję na
  komputer (symulacja z emulowaną kartą) i programy testowe.
- `radio-tests/` — kafelek DOOM w menu radia, napis „Modified firmware by SP8RPA” na ekranie startowym
  radia (`boot_banner.S`) i pierwsze testy (ekran, karta SD, okno diagnostyczne).
- `docs/HARDWARE.md` — co udało się ustalić o sprzęcie IC-705 (ekran, karta SD, panel przedni,
  pokrętła, dźwięk), z oznaczeniem, skąd to wiadomo.
- `patches/doomgeneric.patch` — nasze poprawki silnika; `scripts/get_doomgeneric.sh` pobiera silnik.
- `tools/` — generator czcionki, sprawdzanie zaczepów w firmware.

## Budowanie / Building

Potrzebne: `clang`, `ld.lld`, `git`, `python3` (Linux).

```sh
./scripts/get_doomgeneric.sh      # pobiera silnik Dooma i nakłada poprawki
cd src
./build.sh arm                    # DOOM.BIN dla radia
./build.sh host                   # wersja na komputer (symulacja)
```

Plik gry: *Freedoom: Phase 1* z <https://freedoom.github.io> (nie ma go w repo).

## Licencja / Licence

**GPL-3.0-or-later z dodatkowym warunkiem (punkt 7(b))**: każda kopia i każda przeróbka musi
zachować napis **„Modified firmware by SP8RPA”** — w plikach, w dokumentacji i na ekranie startowym
radia. Szczegóły: `LICENSE`, `ADDITIONAL_TERMS.md`, a części innych autorów: `NOTICE.md`.

*GPL-3.0-or-later with an additional term under section 7(b): every copy and every modified version
must keep the attribution "Modified firmware by SP8RPA" in the source, the documentation and on the
radio's start-up screen. See `LICENSE`, `ADDITIONAL_TERMS.md` and `NOTICE.md`.*

Repo nie zawiera firmware Icom ani pliku gry. Doom® jest znakiem towarowym id Software; projekt nie
jest powiązany z id Software ani z Icom.

73 de SP8RPA
