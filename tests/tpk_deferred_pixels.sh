#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-tpk-composition.XXXXXX")
trap 'rm -rf "$work"' EXIT
obj=${TPK_SETTINGS_OBJ:-/tmp/nuvio-tpk-settings-obj}
# Reuse the native platform-service objects from the Samsung CPU fixture.
bash tests/tpk_settings_perf.sh >/dev/null
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/gfx.c|src/ajustes.c|src/nuvem.c) continue;; esac
  objects+=("$obj/$(echo "$source" | tr / _).o")
done
flags=(-O2 -g -pthread -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-deprecated-declarations -Wno-macro-redefined)
cc "${flags[@]}" -DNV_TPK -c tests/tpk_deferred_pixels.c -o "$work/probe.o"
cc "${flags[@]}" src/ajustes.c src/nuvem.c "${objects[@]}" "$work/probe.o" \
  -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL -o "$work/test"
mkdir "$work/data"
"$work/test" "$work/data"
