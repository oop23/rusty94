#!/usr/bin/env bash
# Self-contained test build for other PCs / beta testers:  bash tools/make_dist.sh [out-dir]   (default warsztat/wydania/dist-beta)
#  - the exe links the MinGW runtime statically (libgcc, libstdc++, winpthread): it needs only SDL2.dll next to it
#    and the Windows 10/11 UCRT. The dev build linked libwinpthread-1.dll dynamically, which exists only where MinGW
#    is installed ("libwinpthread-1.dll not found" on other machines).
#  - all of assets/, UltimaChip R included (the user's call: the test build carries everything that works). No cfg,
#    no save: a tester gets the first-run setup.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="${1:-warsztat/wydania/dist-beta}"
mkdir -p "$OUT"

python tools/sound_libs.py
windres res/rusty.rc -O coff -o res/rusty_res.o
GIT="$(git rev-parse --short HEAD)"
g++ -std=c++17 -O2 -DSDL_MAIN_HANDLED -DSVGM_STATIC -DNDEBUG "-DRUSTY_GIT=\"$GIT\"" \
  -Isrc -Icores -Ithird_party/svgm/libsvgm/include -Ithird_party/svgm/spec -Ithird_party/svgm/third_party/snes_spc -Ithird_party/pmdmini/src \
  -I"third_party/SDL2-2.32.10/x86_64-w64-mingw32/include/SDL2" \
  -L"third_party/SDL2-2.32.10/x86_64-w64-mingw32/lib" \
  src/main.cpp src/assets.cpp src/audio.cpp src/entity_registry.cpp src/game.cpp src/snes_sfx.cpp \
  src/visual_scene.cpp src/ogg_vorbis.cpp platforms/pc/pc.cpp third_party/svgm/cores.o res/rusty_res.o \
  third_party/pmdmini/libpmdmini.a third_party/svgm/libsvgm_rusty.a \
  -lSDL2 -static-libgcc -static-libstdc++ -Wl,-Bstatic -lstdc++ -lwinpthread -Wl,-Bdynamic -s \
  -o "$OUT/RustyWesternReboot.exe"
bash tools/build_launcher.sh "$OUT/Rusty94_DOS.exe"          # the computer of 1994 that starts the game (launcher/)
for l in PL EN; do cp "docs/manuals/Rusty_Handbook_90s_$l.pdf" "$OUT/$([ $l = PL ] && echo Instrukcja || echo Manual).pdf"; done
cp third_party/SDL2-2.32.10/x86_64-w64-mingw32/bin/SDL2.dll "$OUT/" 2>/dev/null || cp SDL2.dll "$OUT/"

sed 's/$/\r/' CHANGELOG.md > "$OUT/CHANGELOG.txt"   # opens in Notepad

# who made the libraries and on what terms: our list, then the licences word for word
{ cat docs/LICENSES_HEAD.txt; n=0
  for f in third_party/SDL2-2.32.10/LICENSE.txt third_party/pmdmini/inherits/COPYING third_party/svgm/third_party/ymfm/LICENSE third_party/gme_src/license.txt; do
    n=$((n+1)); printf '\n\n======== text %d ========\n\n' $n; cat "$f"; done; } | tr -d '\r' | sed 's/$/\r/' > "$OUT/LICENSES.txt"

python tools/export_assets.py pc "$OUT/assets"   # pictures as PNG; a stray file is named, not deleted

echo "--- imports (must be only SDL2.dll + Windows):"
objdump -p "$OUT/RustyWesternReboot.exe" | grep "DLL Name" | grep -viE "kernel32|user32|gdi32|api-ms-win|msvcrt|advapi32|shell32|ole32|winmm|imm32|version|setupapi|oleaut32" || true
du -sh "$OUT"
