#!/bin/bash
# The PC launcher (launcher/) for Windows. Needs the objects of the game: give their folder, or they are compiled into warsztat/porty/launcher.
#   bash tools/build_launcher.sh out.exe [folder of the game's objects]
cd "$(dirname "$0")/.." || exit 1
OUT=${1:-Rusty94_Launcher.exe}; D=${2:-warsztat/porty/launcher}; mkdir -p "$D"
[ -n "$2" ] || rm -f "$D"/{assets,audio,entity_registry,snes_sfx,ogg_vorbis,pc}.o      # our own ones are made anew
INC="-Isrc -Icores -Ithird_party/svgm/spec -Ithird_party/svgm/libsvgm/include -Ithird_party/svgm/third_party/snes_spc -Ithird_party/SDL2-2.32.10/x86_64-w64-mingw32/include/SDL2 -Ithird_party/pmdmini/src"
FLAGS="-std=c++17 -O2 -Wall -Wextra -DSDL_MAIN_HANDLED -DSVGM_STATIC $INC"
PARTS="assets audio entity_registry snes_sfx ogg_vorbis pc"
for n in $PARTS; do f=src/$n.cpp; [ -f $f ] || f=platforms/pc/$n.cpp; [ -f "$D/$n.o" ] || echo "$f $D/$n.o"; done | xargs -r -P 6 -L 1 sh -c 'g++ '"$FLAGS"' -c $0 -o $1' || exit 1
g++ $FLAGS launcher/src/main.cpp launcher/src/run.cpp $(for n in $PARTS; do echo "$D/$n.o"; done) third_party/svgm/cores.o res/rusty_res.o third_party/pmdmini/libpmdmini.a third_party/svgm/libsvgm_rusty.a \
  -Lthird_party/SDL2-2.32.10/x86_64-w64-mingw32/lib -lSDL2 -static-libgcc -static-libstdc++ -Wl,-Bstatic -lstdc++ -lwinpthread -Wl,-Bdynamic -mwindows -s -o "$OUT" || exit 1
echo "ok $OUT"
