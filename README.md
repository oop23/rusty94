# Rusty '94: the engine

This is the source code of **Rusty '94**, a free, non-commercial fan port of *Rusty* (C-Lab, 1993, NEC PC-98) for Windows, Linux, the browser, Android, PS Vita and New Nintendo 3DS.

**This is a beta of the source code.** It belongs to the version in `src/version.h` and builds the same game, but it isn't 1.0 yet: things will still move around, and most comments are short notes we wrote for ourselves.

It's the engine, the two Windows launchers and the installer, with the artwork we drew for the installer. The game's graphics, music, stages and texts aren't here, because they aren't ours to license, so we can't put them on GitHub. To build the game you need its files: download the finished game from itch.io or the [project page](https://rusty.ilidans01.eu/) and copy its `assets` folder here. After that you can compile all of it, change it and make it your own.

*Po polsku: niżej.*

## Building it

You need GCC or Clang, CMake 3.16, Python 3 and SDL2.

1. Install the tools.
   - Windows, in the MSYS2 UCRT64 terminal: `pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,python,SDL2}`
   - Debian or Ubuntu: `sudo apt install g++ cmake python3 libsdl2-dev`
   - Fedora: `sudo dnf install gcc-c++ cmake python3 SDL2-devel`
2. Download the finished game (itch.io or the project page; the plain .zip is easiest) and copy its `assets` folder next to this file. Use the same version as in `src/version.h`.
3. Build it:

       cmake -S . -B build
       cmake --build build -j

The program, `Rusty94`, appears next to `assets`. Run it from there. If Windows asks for `SDL2.dll`, copy it from the finished game.

On Windows you also get `Rusty94_DOS`, the launcher that pretends to be a computer from 1994.

## The installer and the disc (Windows)

The launcher, the installer and the one-file setup in the style of 1998 are plain WinAPI programs (`launcher/win98/`). Some of their pictures come from the game, so they sit in `assets/launcher/win98`. Releases up to 0.8.1 don't have that folder, so you need the `assets` of a newer one.

1. Unpack the finished game's .zip into a folder, say `game`, and put your own `Rusty94.exe` and `Rusty94_DOS.exe` in it.
2. In a Bash terminal (MSYS2 or Git Bash) with GCC and Python on the path:

       bash tools/build_win98.sh disc "" game
       python tools/pack_win98.py game Setup.exe disc/SETUP.EXE

`disc` is now everything that goes on the CD, and `Setup.exe` is the same thing in a single file. For a disc image, run `pwsh -File tools/make_iso.ps1 disc Rusty94.iso`.

The installer's own drawings are made by `tools/build_win98_art.py`: change them there and run it (it needs Pillow). To redo the pictures taken from the game you need our workshop files, so that part of the script won't work here.

## Where things are

| folder | what's inside |
|---|---|
| `src/` | the game. It never asks which machine it's on, only what that machine can do (`src/platform.h`) |
| `launcher/src/` | the launcher that plays a computer from 1994: BIOS, DOS, SETUP |
| `launcher/win98/` | the launcher and the installer in the style of 1998; its own drawings are in `art/` |
| `platforms/` | one folder per machine; `platforms/README.md` (in Polish) explains how to add another |
| `cores/` | the emulated sound chips, exact and light versions |
| `third_party/` | libsvgm, pmdmini and stb_vorbis |
| `tools/` | build scripts for the other platforms |

The scripts for the consoles, Android and the browser (`tools/build_*.py`) are the ones we use. They look for their SDKs in a folder called `warsztat`, so expect to change a few paths at the top. Android packages get signed with a key the script makes for you; ours isn't included.

Many comments quote addresses such as `JO 0x3D68` or `ENEMY5 0x9EB`. They point to places in the original programs, which we used to check that the port behaves the same way. "DIAG" stands for our recordings of the original running.

## Licence

The engine, the launchers and the installer are free software under the **GNU General Public License, version 2 or later** (`LICENSE`). Libraries keep their own terms, listed in `LICENSES.txt`. `SOUNDS.md` says where every sound effect in the finished game comes from.

Rusty © 1993 C-Lab. The game, its characters, story, music and art belong to their owners, and this licence doesn't cover them. We have no connection with C-Lab. Please don't sell this.

## Po polsku

To kod źródłowy gry **Rusty '94**, darmowego fanowskiego portu *Rusty* (C-Lab, 1993, NEC PC-98). **To wersja beta kodu źródłowego.** Odpowiada wersji gry zapisanej w `src/version.h` i buduje się z niej ta sama gra, ale to jeszcze nie 1.0: sporo może się w niej zmienić, a większość komentarzy to krótkie notatki, które pisaliśmy dla siebie.

W środku jest silnik, oba launchery na Windows i instalator razem z rysunkami, które zrobiliśmy specjalnie dla niego. Grafika, muzyka, etapy i teksty gry nie są nasze, więc nie możemy ich wrzucić na GitHuba. Do zbudowania gry potrzebujesz jej plików: pobierz gotową grę z itch.io albo ze [strony projektu](https://rusty.ilidans01.eu/) i skopiuj tu jej folder `assets`. Potem możesz skompilować całość, zmieniać ją i przerabiać po swojemu.

1. Zainstaluj GCC lub Clang, CMake, Pythona 3 i SDL2 (polecenia dla Twojego systemu są wyżej).
2. Pobierz gotową grę (najwygodniej zwykły .zip) w tej samej wersji co `src/version.h` i skopiuj z niej folder `assets` obok tego pliku.
3. Zbuduj: `cmake -S . -B build`, potem `cmake --build build -j`. Program `Rusty94` pojawi się obok folderu `assets`. Jeśli Windows upomni się o `SDL2.dll`, skopiuj go z gotowej gry. Na Windows powstanie też `Rusty94_DOS`, czyli launcher udający komputer z 1994 roku.

**Instalator i płyta (Windows).** Część obrazków instalatora pochodzi z gry i leży w `assets/launcher/win98`. Wydania do 0.8.1 włącznie nie mają tego folderu, więc potrzebujesz `assets` z nowszego.

1. Rozpakuj .zip z gotową grą do folderu, na przykład `game`, i podmień w nim `Rusty94.exe` oraz `Rusty94_DOS.exe` na swoje.
2. W terminalu Bash (MSYS2 albo Git Bash) wpisz `bash tools/build_win98.sh disc "" game`. W folderze `disc` powstanie zawartość płyty.
3. Instalator w jednym pliku: `python tools/pack_win98.py game Setup.exe disc/SETUP.EXE`. Obraz płyty: `pwsh -File tools/make_iso.ps1 disc Rusty94.iso`.

Silnik, launchery i instalator są na licencji **GNU GPL 2 lub nowszej**. Rusty © 1993 C-Lab: postacie, fabuła, muzyka i grafika należą do właścicieli i ta licencja ich nie obejmuje. Projekt jest niekomercyjny. Nie sprzedawaj go.
