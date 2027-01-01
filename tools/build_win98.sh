#!/bin/bash
# The disc of the reissue of 1998 (launcher/win98): AUTORUN.EXE, SETUP.EXE and the one-file package, plain Windows, no library of anybody's.
#   bash tools/build_win98.sh out-dir [game.exe to make the pictures anew with, or ""] [game-dir]
#   Our drawings are in launcher/win98/art, the pictures made from the game in assets/launcher/win98 (tools/build_win98_art.py makes both).
#   With a ready game folder (tools/make_dist.sh, or the .zip of a release unpacked) as the third word the disc is made whole: the game goes into DATA1.PAK.
cd "$(dirname "$0")/.." || exit 1
OUT=${1:?where to}; EXE=$2; GAME=$3; D=warsztat/porty/win98; PICS=assets/launcher/win98; mkdir -p "$OUT" "$D"
[ -z "$EXE" ] || python tools/build_win98_art.py "$EXE" || exit 1
[ -f $PICS/SPLASH.bmp ] || { echo "$PICS is missing: copy the assets folder of a release newer than 0.8.1 here"; exit 1; }
mkdir -p $D/own && echo | gcc -c -x c - -o $D/own/default-manifest.o || exit 1       # the compiler would add a manifest of its own beside ours
[ -f $D/vorbis.o ] || gcc -O2 -w -c third_party/stb/stb_vorbis.c -o $D/vorbis.o || exit 1
for p in "SETUP setup" "AUTORUN autorun" "PACKAGE package"; do set -- $p
  windres -I launcher/win98/art -I $PICS -I launcher/win98 -D$1 launcher/win98/win98.rc -O coff -o $D/$2_res.o &&
  g++ -B $D/own/ -std=c++20 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0602 -municode -mwindows launcher/win98/$2.cpp $D/$2_res.o $([ $1 = SETUP ] && echo $D/vorbis.o) -static -s -lgdi32 -lole32 -luuid -lshell32 -ladvapi32 -lcabinet -lwinhttp -lbcrypt -lwinmm -o "$([ $1 = PACKAGE ] && echo $D || echo "$OUT")/$1.EXE" || exit 1; done
sed 's/$/\r/' launcher/win98/README.TXT > "$OUT/README.TXT"
printf '[autorun]\r\nopen=AUTORUN.EXE\r\nicon=AUTORUN.EXE,0\r\nlabel=RUSTY94GOLD\r\n' > "$OUT/AUTORUN.INF"
if [ -n "$GAME" ]; then
  cp "$OUT/AUTORUN.EXE" "$GAME/Rusty94_Launcher.exe" && cp "$GAME"/{Manual,Instrukcja}.pdf "$OUT/" && python tools/pack_win98.py "$GAME" "$OUT/DATA1.PAK" || exit 1; fi
echo "ok $OUT"
