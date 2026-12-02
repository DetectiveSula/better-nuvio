#!/bin/bash
set -euo pipefail
tree=${1:?Supply improved source tree}
obj=${2:-/tmp/nuvio-tpk-settings-obj}
work=$(mktemp -d /tmp/nuvio-renderer-regression.XXXXXX)
trap 'rm -rf "$work"' EXIT
flags=(-O1 -g -pthread -I"$tree/src" -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in "$tree"/src/*.c "$tree"/src/dts/*.c; do
 relative=${source#"$tree/"}
 case "$relative" in src/main.c|src/gfx.c|src/ajustes.c|src/nuvem.c|src/s90_lab.c|src/s90_auto.c|src/s90_debug_bridge.c|src/s90c_probe.c) continue;; esac
 objects+=("$obj/${relative//\//_}.o")
done
for name in s90_lab s90c_probe; do
 cc "${flags[@]}" -DNV_TPK -DNV_SEM_ATUALIZACAO -c "$tree/src/$name.c" -o "$work/$name.o"
done
cc "${flags[@]}" -DNV_TPK -DNV_SEM_ATUALIZACAO -c "$tree/tests/s90_pixels.c" -o "$work/pixels.o"
cc "${flags[@]}" "$tree/src/ajustes.c" "$tree/src/nuvem.c" "${objects[@]}" "$work/s90_lab.o" "$work/s90c_probe.o" "$work/pixels.o" \
 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL -o "$work/test"
mkdir "$work/data"
"$work/test" "$work/data"
