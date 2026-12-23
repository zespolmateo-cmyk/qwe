# Mateo Vocal Suite v1.3.1 (Mateo Audio)

Oryginalna, kompletna wtyczka wokalowa **VST3 + Standalone** (C++20 / JUCE) z polskim interfejsem, ciemnymi orzechowymi boczkami, złotym logo **M∞ MATEO AUDIO**, klikalnymi diodami **złoto / szafirowy błękit**, silnikiem głośności **LUFS / True Peak (ITU-R BS.1770)** oraz **160 presetami stylistycznymi** (po 20 w każdej z 8 zakładek).

## Co nowego w v1.3.1
* **Nowe okno** zrobione wprost z grafik projektowych (można zmieniać rozmiar od 840 do 2048 px).
* **STROJENIE:** nowy silnik bez trzasków, działa też przy 96 i 192 kHz.
* **Opóźnienie wtyczki** jest zawsze takie, jakie wtyczka zgłasza do DAW, także przy wyłączonym strojeniu i w obejściu.
* **LIMITER TP:** działa z wyprzedzeniem i jest na samym końcu toru, za suwakiem `WYJŚCIE`.
* **POGŁOS:** `WYBRZMIEWANIE` odpowiada prawdziwemu czasowi, `ROZMIAR` zmienia wielkość pomieszczenia.
* **LUFS:** pomiar całości działa bez ograniczenia czasu. `Auto na żywo` nie spłaszcza już różnic między cichymi i głośnymi fragmentami.
* **A/B:** wyrównanie głośności działa we właściwą stronę; projekt zapamiętuje oba ustawienia i wybrane style.
* Włączanie modułów nie trzaska. Dwuklik na gałce = wartość domyślna, prawy przycisk = wpisanie liczby, `Shift` = dokładniejszy ruch.
* Style kart `STROJENIE` i `BARWA` oraz 5 dodatkowych platform są w menu `•••`.

## Nowości i funkcje w v1.3
* **Wygląd studyjny z orzechowymi boczkami:** subtelne zróżnicowanie odcienia szczotkowanego metalu między panelami (ciepły brąz przy `BARWIE`, ciemny grafit przy `KOREKTORZE`, głęboki bursztyn przy `POGŁOSIE`), kreski kalibracyjne wokół wszystkich pokręteł, znaczniki zera na regulacjach dwukierunkowych (`WYSOKOŚĆ`, `FORMANT`, `WZMOCNIENIE` oraz wzmocnienia EQ).
* **Klikalne bezobwódkowe diody LED 3D na każdej z 8 zakładek:**
  * **Złota dioda** = moduł włączony (`ON`).
  * **Niebieska (szafirowa) dioda** = moduł wyłączony (`OFF`).
  * Kliknięcie bezpośrednio w diodę przełącza dany efekt niezależnie od aktywnej zakładki.
* **Spójny dolny pasek `WEJŚCIE` / `WYJŚCIE` na każdej zakładce:** skala `-48  -24  -12  -6  0`, wskaźnik przesteru, bieżący odczyt szczytowy **Peak dB**, klikalny wskaźnik **LUFS** (kliknięcie przełącza **`I`** Integrated → **`S`** Short-Term → **`M`** Momentary) oraz suwaki trim.
* **8 modułów DSP w C++20:**
  1. **STROJENIE** — detektor wysokości YIN, 9 skal, klikana klawiatura `C3–E6` z `BLOKADĄ NUT`, 4 tryby (`Przejrzysty`, `Naturalny`, `Nowoczesny`, `Twarde strojenie`), `WYSOKOŚĆ` / `FORMANT`, `ZACHOWAJ WIBRATO`, `OCHRONA SYBILANTÓW`.
  2. **BARWA** — tryby `Lampa` / `Taśma` / `Tranzystor` (2× oversampling w trybie `HQ`), podświetlany analogowy wskaźnik **`VU`** (pojedyncza skala `-20…0…+3`) i żywy wykres krzywej nasycenia.
  3. **DYNAMIKA** — bramka szumów, kompresor z miękkim kolanem, dynamiczny de-esser, podwójny miernik **`REDUKCJA (GR)`** i **`DE-ESSER (DE)`** (wypełniany od `0 dB` w lewo) oraz wykres krzywej kompresji.
  4. **KOREKTOR (EQ)** — 6-pasmowy korektor (`HPF`, `DÓŁ`, `ŚR.1`, `ŚR.2`, `POWIETRZE`, `LPF`), pełny układ `2×6` z pokrętłami **`ŚR.1 Q`** i **`ŚR.2 Q`**, podgląd widma **FFT** oraz 6 węzłów przeciąganych myszką (kółko myszy reguluje `Q` na `ŚR.1` / `ŚR.2`).
  5. **DUBLER** — 2 lub 4 głosy z radarowym wskaźnikiem szerokości stereo (`L – C – R`, `LEAD`).
  6. **OPÓŹNIENIE (Delay)** — echo stereo / `PING-PONG` z `SYNC Z TEMPEM`, filtrami HPF/LPF, duckingiem i wykresem zanikających odbić `L/R`.
  7. **POGŁOS (Reverb)** — pogłos wokalowy z wykresem obwiedni (`PRE-DELAY`, wczesne odbicia i ogon wybrzmiewania).
  8. **LUFS / PLATFORMY** — pomiar ITU-R BS.1770 (`I`/`S`/`M`, `LRA`, `True Peak` 8×), 12 przycisków platform (`YouTube`, `Spotify`, `Spotify Głośny`, `Spotify Cichy`, `Apple Music`, `Tidal`, `Amazon`, `Deezer`, `SoundCloud`, `TikTok`, `Podcast`, `EBU R128`) + 5 dodatkowych w menu `•••` (`Podcast Mono`, `ATSC A/85`, `Radio / Klub`, `CD Master`, `Własny`), 4 tryby auto (`Ręczny`, `Skan stały`, `Auto na żywo`, `Normalizuj`), **`LIMITER TP`**, **`AUTO-UCZENIE`**, **`RESET`** oraz **`DOPASUJ TERAZ`**.
  * *Uwaga:* progi głośności platform streamingowych są wartościami orientacyjnymi — każdą wartość można ręcznie skorygować pokrętłem `CEL LUFS` / `SUFIT TP`.
* **Presety:**
  * **160 presetów stylistycznych** (po 20 w każdej zakładce): `Disco Polo`, `Folk / Biesiada`, `Dance / Eurodance`, `Techno`, `House`, `Rock`, `Latino / Reggaeton`, `Pop`, `R&B / Soul`, `Hip-Hop / Rap`, `Trap`, `Ballada`, `Blues / Jazz`, `Country`, `Reggae`, `Metal`, `Indie / Alternatywa`, `Klub / EDM`, `Akustyczny / Unplugged`, `Lektor / Podcast`.
  * **28 presetów globalnych** w górnej belce (8 wokalowych + 20 pełnych stylów), opcjonalna **kompensacja głośności A/B** w menu `•••` oraz zapis/odczyt własnych plików XML (`Dokumenty\Mateo Audio\Mateo Vocal Suite\Presets\`).

## Kompilacja na Windows przez GitHub Actions (zalecane)
1. Rozpakuj `MateoVocalSuite_v1.3.1.zip`.
2. Utwórz nowe repozytorium na GitHubie (publiczne lub prywatne) i wgraj całą zawartość folderu `MateoVocalSuite` (razem z ukrytym folderem `.github/workflows/build.yml` oraz `.gitignore`).
3. Przejdź do zakładki **Actions** — uruchomi się workflow **Build Mateo Vocal Suite v1.3.1 (Windows VST3 & Standalone)** (lub kliknij **Run workflow**).
4. Po zakończeniu pobierz artefakt **`MateoVocalSuite-Windows-v1.3.1`**.
5. Skopiuj folder `Mateo Vocal Suite.vst3` do:
   `C:\Program Files\Common Files\VST3\`
   (a opcjonalnie `Mateo Vocal Suite.exe` w dowolne miejsce jako aplikację Standalone).
6. Przeskanuj wtyczki VST3 w Cubase lub innym DAW.

## Kompilacja lokalna (Windows, Visual Studio 2022 + CMake)
```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64 -DMATEO_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```
> `CMakeLists.txt` pobiera JUCE automatycznie przez `FetchContent` (`JUCE_TAG=8.0.4`).
