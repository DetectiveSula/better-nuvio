#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=${1:?Supply output directory};mkdir -p "$out";out=$(cd "$out"&&pwd)
obj=${SOURCE_MENU_OBJECTS:-/tmp/nuvio-sources-objects}
work=$(mktemp -d /tmp/nuvio-sources-menu.XXXXXX);trap 'rm -rf "$work"' EXIT
flags=(-O1 -g -pthread -Isrc -Itests -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-deprecated-declarations -Wno-macro-redefined)
if [ "${SOURCE_MENU_UBSAN:-0}" = 1 ];then flags+=(-fsanitize=undefined -fno-sanitize-recover=undefined);fi
objects=()
for source in src/*.c src/dts/*.c;do
 case "$source" in src/main.c|src/streams.c|src/ajustes.c|src/nuvem.c)continue;;esac
 object="$obj/${source//\//_}.o"
 # The graphical test uses the ordinary account implementation. The settings
 # timing fixture separately builds the TPK account mock under a -tpk name.
 if [ ! -f "$object" ] || [ "$source" -nt "$object" ];then cc "${flags[@]}" -c "$source" -o "$object";fi
 objects+=("$object")
done
for variant in after before;do
 extra=()
 if [ "$variant" = before ];then
  if [ -n "${SOURCE_MENU_BASELINE:-}" ];then cp "$SOURCE_MENU_BASELINE" "$work/streams-before.c";else git show HEAD:src/streams.c > "$work/streams-before.c";fi
  extra=(-DNV_SOURCES_BASELINE "-DNV_SOURCES_IMPLEMENTATION=\"$work/streams-before.c\"")
 fi
 cc "${flags[@]}" ${extra[@]+"${extra[@]}"} -DNV_SHOT_HOOKS -c tests/sources_menu.c -o "$work/probe.o"
 cc "${flags[@]}" src/ajustes.c src/nuvem.c "${objects[@]}" "$work/probe.o" -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL -o "$work/test"
 mkdir "$work/$variant"
 NUVIO_DADOS="$work/$variant" NUVIO_TESTE_DIR="$work/$variant" "$work/test" "$out/$variant"
done
cc -O1 -I/opt/homebrew/include tests/sources_menu_pixels.c -L/opt/homebrew/lib -lSDL2 -lSDL2_image -o "$work/pixels"
"$work/pixels" "$out/before-01-list.png" "$out/after-01-list.png"
