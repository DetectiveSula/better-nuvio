#!/bin/bash
# The scrub filmstrip in the real player (GL window, not in the suite).
#   bash tests/player_fita_shot.sh <dir>
# Objects are compiled in parallel into $NV_OBJ (kept between runs if set).
set -euo pipefail
cd "$(dirname "$0")/.."
saida="${1:?output dir}"
mkdir -p "$saida"
obj="${NV_OBJ:-$(mktemp -d "${TMPDIR:-/tmp}/nuvio-fita.XXXXXX")}"
mkdir -p "$obj/dados"
flags=(-DNV_SHOT_HOOKS -O1 -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2
       -Wno-deprecated-declarations -Wno-macro-redefined)
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/player.c) continue;; esac
  echo "$source"
done | NV_FLAGS="${flags[*]}" xargs -P "$(sysctl -n hw.ncpu)" -n 1 sh -c \
  'o="$0/$(echo "$1" | tr / _).o"; [ "$o" -nt "$1" ] || cc $NV_FLAGS -c "$1" -o "$o"' "$obj"
cc "${flags[@]}" -c tests/player_fita_shot.c -o "$obj/shot.o"
cc "$obj"/*.o -o "$obj/shot" -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL
for vidro in 0 1; do
  NUVIO_SHOT_IDIOMA=1 NUVIO_SHOT_VIDRO=$vidro NUVIO_DADOS="$obj/dados" NUVIO_TESTE_DIR="$obj/dados" \
    "$obj/shot" "$saida"
done
for f in "$saida"/*.bmp; do sips -s format png "$f" --out "${f%.bmp}.png" >/dev/null && rm "$f"; done
