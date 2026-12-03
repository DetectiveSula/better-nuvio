#!/bin/bash
# Home artwork retention under the Samsung .tpk cache policy (see tests/tex_retencao.c).
# TEX_SRC overrides the tex_cache.c under test (before/after comparisons).
set -eu
cd "$(dirname "$0")/.."
TMPDIR="${TMPDIR:-/tmp}"; TMPDIR="${TMPDIR%/}"
obj=${PS_OBJ:-$TMPDIR/nuvio-poster-scroll-obj}
mkdir -p "$obj"
FLAGS="-O1 -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-deprecated-declarations -Wno-macro-redefined -DNV_TEX_HARNESS_TPK"
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/tex_cache.c) continue;; esac
  o="$obj/$(echo "$source" | tr / _).o"
  [ "$o" -nt "$source" ] || echo "$source"
done | xargs -P 8 -I{} sh -c 'cc '"$FLAGS"' -c "$1" -o "$2/$(echo "$1" | tr / _).o"' _ {} "$obj"
src="${TEX_SRC:-src/tex_cache.c}"
abs_src="$(cd "$(dirname "$src")" && pwd)/$(basename "$src")"
tmpc="$obj/retencao.test.c"  # not *.o / *.c globbed by poster_scroll.sh
sed -e "s#\.\./src/tex_cache\.c#$abs_src#" tests/tex_retencao.c > "$tmpc"
cc $FLAGS -iquote src -c "$tmpc" -o "$obj/retencao.test-obj"
cc $(ls "$obj"/*.o | grep -v harness.o) "$obj/retencao.test-obj" -o "$obj/tex_retencao" \
  -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL
"$obj/tex_retencao"
