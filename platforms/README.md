# Jak dodać nowe urządzenie (np. Miyoo Mini Plus)

Gra w `src/` nie zna nazwy urządzenia. Pyta o cechy i usługi z `src/platform.h`, a odpowiada jeden katalog stąd. W `src/` nic się nie zmienia.

1. **Nowy katalog** `platforms/<nazwa>/` z jednym plikiem `.cpp`. Dla maszyny z pełnym SDL2 i jednym ekranem wystarczy dołączyć gotowe odpowiedzi:
   - `common/desktop.inl`: całe SDL2, zwykły pad A B X Y, bez własnych wątków,
   - `common/one_screen.inl`: jeden ekran.
   Do tego zostają `traits()`, `start()`, `enterDataFolder()`, `prepareData()` i `usage()`. Wzór: `pc/pc.cpp`.
2. **Cechy** (`Traits`), które zwykle trzeba ustawić na małej maszynie:
   - `keyboard = window = false`, `windowW`, `windowH`: rozmiar ekranu,
   - `keepsAllArt = false`: mało pamięci; `oneEdition = true`: bardzo mało,
   - `shrinksPictures = true`: ekran ma mniej linii niż 400,
   - `logoFilm = true`: logo z filmu zamiast rysowania na żywo,
   - `writesBehind = true`: wolna karta, zapis w osobnym wątku,
   - `soundRate`, `soundBlock`, `loudness`: dźwięk,
   - `dataFolder`, `saveFolder`: gdzie są dane i gdzie wolno pisać.
3. **Przyciski**: jeśli nazwy albo układ są inne niż na zwykłym padzie, zamiast `plain_pad.inl` daj własne `padLayout`, `padSign`, `padWord`, `buttonSheet`. Wzór: `vita/buttons.cpp`, `n3ds/buttons.cpp`; do tego `own_pad.inl`. Gotowe znaki (PlayStation, Xbox, Nintendo) są w `common/signs.inl`; `plain_pad.inl` dobiera je do podłączonego pada. Menu i podpowiedzi biorą je same.
4. **Skrypt** `tools/build_<nazwa>.py`: kompiluje `src/*.cpp` i `platforms/<nazwa>/*.cpp`, na końcu pakuje dane. Opcja `--native` ma tylko kompilować.
5. **Jedna linia** w `tools/build_all.py` i jedna w `tools/pack_release.py`.

Zasada: brakuje odpowiedzi na jakieś pytanie? Dodaj cechę do `platform.h` z wartością domyślną. Nigdy `#ifdef` z nazwą urządzenia w `src/`.

Podgląd na PC: `RUSTY_CONSOLE=1` (konsola z jednym ekranem), `RUSTY_CONSOLE=2` (dwa ekrany).
