# Doom na IC-705: co ustalono o sprzęcie (2026-11-29..30)

Poboczny projekt „dla zabawy” (decyzja właściciela 29.11: osobny obraz, bez APRS i FT8).
Przy okazji wyszło sporo rzeczy przydatnych dla całego projektu: **jak przejąć radio
i działać bez fabrycznego programu** — ekran, karta SD, klawisze, pokrętła, dźwięk,
restart. Ten plik zbiera ustalenia z dowodami; kod jest obok.

Etykiety dowodów: VERIFIED_STATIC = odczytane z kodu firmware, HYPOTHESIS = przypuszczenie, **OWNER_REPORTED** = właściciel nagrał/sfotografował
na radiu (numer filmu/zdjęcia z rozmowy). Nic tu nie nadaje i nie zapisuje na karcie.

## 1. Przejęcie radia i restart

| ustalenie | dowód |
|---|---|
| Zadania RTOS działają w trybie SYS, więc `cpsid if` w kodzie wołanym z zaczepu klawisza wyłącza przerwania i zatrzymuje radio | VERIFIED_STATIC (repo), OWNER_REPORTED d01: ekran zamarł ~10 s |
| Fabryczna funkcja restartu **0x200780B4** (watchdog WTCSR 0xFCFE0000, tryb resetu) — wywołana z naszego kodu restartuje radio do normalnego startu | VERIFIED_STATIC (`tools/verify_doom_tile.py`), OWNER_REPORTED d01/d03/d04/d05: radio wraca samo |
| Watchdog przy starcie jest wyłączany (0x2007C220, WTCSR=0xA518) — zatrzymane radio się samo nie restartuje | VERIFIED_STATIC; OWNER_REPORTED: stan trwał tyle, ile chcieliśmy |
| Mapa MMU: `.data`/sterta (0x20380000..) mają ten sam atrybut co kod → można tam wykonywać kod | VERIFIED_STATIC (`mmu_map.py`), OWNER_REPORTED: DOOM.BIN działa spod 0x20400000 |
| Tablica stron MMU (TTBR0) leży pod **0x20000000** (zapis `mcr p15,0,r0,c2,c0,0` pod 0x201251E4, r0 = 0x20000000 \| 9); fabryczny restart 0x200780B4 używa tylko rejestrów → statycznie obszar 0x20380000..0x20400000 wygląda na wolny | VERIFIED_STATIC; **ale** patrz niżej — w wersji 0.5 coś z tego się nie sprawdziło |
| Pamięć dla gry po zatrzymaniu radia — **sprawdzone na radiu**: 0x20400000..0x2084C000 (DOOM.BIN + sterta), pełnoekranowy bufor roboczy GUI 0x209B3780..0x209E0000 (d01), stos 0x209E0000..0x209F0000. **Nie używać**: wersja 0.5 zajęła też 0x20380000.., pulę DMA 0x2084C000..0x208AE000 i obszar GUI 0x2092D800..0x209B3780 — ekran zapełnił się śmieciami, gra stanęła | OWNER_REPORTED 03.12 (zdjęcie 17546); który z trzech obszarów winny — nieustalone (jedyna warstwa VDC czytająca pamięć to GR2, film 17122, więc to raczej inny sprzęt piszący po tej pamięci) |
| Po przejęciu trzeba zatrzymać **wszystkie 16 kanałów DMA** (CHCTRL +0x28 = CLREN; kanały 8..15 od 0xE8200400) — inaczej dźwięk itp. piszą dalej po pamięci | HYPOTHESIS co do konieczności; OWNER_REPORTED: z zatrzymaniem Doom działa stabilnie |

Program startowy w obrazie (`src/loader.c`, obraz `ic705d05`): kafelek → przerwania off, własny
stos 0x209E0000, DMA stop, karta SD, `DOOM/DOOM.BIN` → 0x20400000, sprawdzenie znacznika
`IC705DOOM` + długości + CRC32, czyszczenie cache (L1 DCCMVAC + PL310 0x3FFFF7B0, ICIALLU), skok.
Dzięki temu kolejne wersje programu wgrywa się **tylko na kartę**, bez flashowania.

## 2. Ekran

| ustalenie | dowód |
|---|---|
| Wyświetlana jest warstwa **GR2** układu VDC5 kanału 0; bufor przełącza się między **0x208AE000** i **0x208EDC00** (podwójne buforowanie) | OWNER_REPORTED film 17122 (okno VDC INFO, `vdcdiag.c`, obraz d02) |
| Format: RGB565, linia 960 B (FLM3 = 0x03C00000), 480×272 (FLM6 = 0x01DF1800) | OWNER_REPORTED j.w.; d03: paski testowe poprawne, orientacja dobra |
| Tablica 0x2032BC88 (wpisy adres + szer./wys.) opisuje **obszary robocze GUI** w 0x2092D800..0x209F3380, nie ekran — pisanie pod 0x209B3780 nic nie pokazało | VERIFIED_STATIC + OWNER_REPORTED d01 (negatywnie) |
| Tablica adresów rejestrów VDC5 (sterownik Renesas) od 0x2030C4F0; kolejność warstw GR0=+0x200, GR1=+0x900, GR2=+0x300, GR3=+0x380 | VERIFIED_STATIC |
| Pisząc do obu buforów + czyszczenie cache (L1 + PL310) obraz zawsze widać; Doom osiąga **62 kl/s** (480×272, skalowanie 320×200 → 435×272) | OWNER_REPORTED zdjęcie 17153 |

## 3. Karta SD bez fabrycznego programu

| ustalenie | dowód |
|---|---|
| SDHI0 0xE804E000 (`sd_init(0, 0xE804E000, …)` @0x2007ACE0, sterownik Renesas) | VERIFIED_STATIC |
| Układ rejestrów 16-bitowy, odstęp 2 B: CMD +0x00, ARG +0x04/+0x06, STOP +0x08, SECCNT +0x0A, INFO1 +0x1C, INFO2 +0x1E, CLK +0x24, SIZE +0x26, BUF0 +0x30, CC_EXT +0xD8 (bit 1 = DMA), HOST_MODE +0xE4 | VERIFIED_STATIC (0x202CD1F0..) + OWNER_REPORTED d04 |
| Po zatrzymaniu radia: HOST_MODE = 1 (BUF0 czytany 32-bitowo), **zegar karty wyłączony** (CLK = 0, trzeba włączyć bit 8), DMA w CC_EXT włączone (trzeba wyłączyć) | OWNER_REPORTED zdjęcie 17143 |
| CMD17 w trybie odpytywania + własny FAT32 z długimi nazwami: **ok. 2,2 MB/s** | OWNER_REPORTED 17143 (karta SDHC, FAT32, partycja od 8192, klaster 32 KB) |

Kod: `src/sd.c`, `src/fat.c` (tylko odczyt). Test: `sdtest.c` (obraz d04).

## 4. Klawisze, pokrętła, dotyk

| ustalenie | dowód |
|---|---|
| **Pokrętło strojenia** = MTU2 kanał 1, TCNT 0xFCFF0386, TMDR = 04 (liczenie faz) | OWNER_REPORTED filmy 17157, 17162 |
| **MULTI** = kwadratura na **P8.10/11**, **PBT** = **P8.0/1** (PPR8 0xFCFE3220) | OWNER_REPORTED 17165 (+8 / −44 przy kręceniu) |
| AF/RF/SQL nie daje zmian na GPIO ani MTU (najpewniej potencjometr przez procesor panelu) | OWNER_REPORTED 17165 (negatywnie) |
| Klawisze idą od **procesora panelu przedniego** („FRONT CPU”) przez **SCIF3** 0xE8008800 z uzgadnianiem: panel daje **P5.4 = 0**, główny: P5.3 jako GPIO (PM5/PMC5/PIPC5… bit 3 = 0), **P5.3 = 0** (PSR5 0xFCFE3114 = 0x00080000), RE w SCSCR, odbiór, potem P5.3 = 1 | VERIFIED_STATIC (0x2006B4E8, 0x2006B220); OWNER_REPORTED 17165/17168 |
| Ramka klawiszy: **`FC 33 b1 b2 FE`**, bit = klawisz wciśnięty, puszczenie = `00 00` | OWNER_REPORTED film 17168 |
| Bity (b1 starszy): MENU 0x0800, FUNCTION 0x8000, M.SCOPE 0x0001, QUICK 0x0002, EXIT 0x0004, AUTO TUNE 0x0010, SPEECH 0x0008, VOX/BK-IN 0x2000, CALL/DR 0x4000, RIT 0x0400, XFC/MPAD/SCAN = 0x0040/0x0080/0x0020 | OWNER_REPORTED 17168 (z położenia palca); prawa kolumna: HYPOTHESIS co do kolejności, w grze działa |
| Fabryczna procedura 0x2006B… (bajty 0x55/0xAA/0xFB) to **protokół aktualizacji firmware panelu**, nie zwykła obsługa | VERIFIED_STATIC |
| Ramki od głównego do panelu: `FB A1..A3 … FE` (polecenia) i `FC <adres> <dane> FE` (0x20120874) | VERIFIED_STATIC |
| Dotyk: przy teście 4 nie przyszła żadna ramka — panel najpewniej wysyła współrzędne dopiero na zapytanie | OWNER_REPORTED 17168 (negatywnie); do zbadania |
| I²C RIIC0..3: mój odczyt dał błąd −6 na wszystkich szynach (brak RDRF/NACKF po adresie) | OWNER_REPORTED 17164; do poprawienia (skopiować kolejność z fabrycznego sterownika) |

Kod: `src/input_ic705.c`. Testy: `inputtest.c` … `inputtest4.c` (jako DOOM.BIN).

## 5. Dźwięk do głośnika

| ustalenie | dowód |
|---|---|
| Wyjście: **SSIF0 0xE820B000**, nadawanie przez **DMA kanał 4** (0xE8200100) z FIFO 0xE820B018, dwa bufory na zmianę, CHCFG 0x6122226C, żądanie DMARS 0xFCFE1008 = 0xE1 | VERIFIED_STATIC (0x200FEF94..0x200FF0C4) |
| SSICR 0x022B0030 (słowo 32 bity, dane 24 bity, zegar z zewnątrz); próbka w górnych 16 bitach | VERIFIED_STATIC |
| Po zatrzymaniu radia SSIF0 dalej taktowany (SSICR 3C2B0033), **ok. 48 kHz** | OWNER_REPORTED 17181/17183 (pomiar 48768 Hz przy zegarze CPU przyjętym 400 MHz → CPU ok. 1,6% wolniejszy) |
| Tryb DMA z przełączaniem zestawów wymaga **ponawiania bitu REN (CHCFG bit 30)** po każdym buforze (fabryka robi to w przerwaniu) — bez tego przesyła 2 bufory i staje | OWNER_REPORTED 17181 (stop) → 17183 (tony słychać) |
| Po zatrzymaniu procesora głównego **odbiornik pracuje dalej**: odbierany sygnał słychać w głośniku razem z dźwiękiem gry — tor audio odbioru omija nasz SSIF0 (inaczej by zamilkł) | OWNER_REPORTED 03.12 (wersja 0.6 gry) |
| Dźwięk z procesora **słychać w głośniku przy zatrzymanym radiu**, bez PTT | OWNER_REPORTED 17183 (tony 434 / 1730 Hz, syrena) |

Kod: `plat_ic705.c` (plat_audio_*), `sound_ic705.c` (efekty, 8 kanałów), `music/` (muzyka:
emulacja OPL3 z chocolate-doom + GENMIDI). Test: `audiotest.c`.

## 6. Pozostałe

- Czas: licznik cykli procesora (PMCCNTR, dzielnik /64) — wystarcza, bez przerwań.
- Brak sprzętowego `udiv` (Cortex-A9) i brak libgcc → własne `__aeabi_*` (`src/arm_rt.c`).
- Kod C w obrazie musi mieć `.bss` = 0 (kontrola C11): `-fno-zero-initialized-in-bss` (nowy klucz
  `cflags` w konfiguracji buildera).
- Freedoom 0.8: nazwy mapy kolorów Booma w polach tekstur (MFADEMAP) — traktowane jak „brak tekstury”;
  dema z innej wersji silnika — pomijane; pusta strona CREDIT (1×1) zostawiała resztki menu —
  patrz `patches/doomgeneric.patch`.

## Pliki

- `radio-tests/doom_tile.S` — kafelek na 2. stronie FUNCTION (element 793) wołający `doom_takeover()`.
- `radio-tests/doomtest.c` (d01/d03 paski), `vdc_win.S` + `vdcdiag.c` (d02 VDC INFO), `sdtest.c` (d04).
- `src/` — program startowy (`loader.c`, d05) i cały port Dooma; `src/build.sh` (arm / host / test).
- `patches/doomgeneric.patch` — zmiany w doomgeneric (commit e257a095).
- `src/music/` — kopie plików chocolate-doom (commit a2dfd51f, GPL-2.0+): `opl.c` bez SDL,
  `i_oplmusic.c` bez `const`, MIDI w pamięci (`memfile.c`, `compat.h`), nowy `opl_ic705.c`.
- `tools/verify_doom_tile.py` — piny dla konfiguracji `doom01`/`doom04`/`doom05`.

Konfiguracje buildera (narzędzie składające obraz firmware jest w prywatnym repo badawczym, bo pracuje na pliku firmware Icom): `doom01` (obecnie = ic705d03, paski w obu buforach), `doom02` (VDC INFO),
`doom04` (test karty), `doom05` (program startowy Dooma). Wgrane obrazy: d01 a68046a0…, d02 f9e2c7bf…
(odtwarzalny bajt w bajt), d03 e176d6e9…, d04 6a55bee9…, d05 07ba318a…. Obecne źródła dają inne sumy
dla d03/d04/d05 (wspólny `doom_tile.S` ma teraz napis PLAY, `plat_ic705.c`/`console.c` mają dodany
kod dźwięku) — zachowanie programu startowego bez zmian.

**Nigdy w repo:** firmware Icom, pliki `.dat`, plik gry (WAD) — tylko kod i ustalenia.
