#!/bin/bash
set -euo pipefail
lab=$(cd "$(dirname "$0")" && pwd)
tree=${1:?Supply isolated improved source}
base=${2:?Supply frozen bootstrap source}
obj=${3:-/tmp/nuvio-tpk-settings-obj}
work=$(mktemp -d /tmp/nuvio-outline.XXXXXX)
trap 'rm -rf "$work"' EXIT
python3 - "$base/src/text.c" "$work/reference_outline.inc" <<'PY'
from pathlib import Path
import sys
text=Path(sys.argv[1]).read_text()
start=text.index('void txt_desenhar_borda(')
end=text.index('\nvoid txt_desenhar_tom(',start)
Path(sys.argv[2]).write_text(text[start:end].replace('void txt_desenhar_borda(', 'static void reference_outline('))
PY
flags=(-O2 -g -pthread -I"$tree/src" -I"$work" -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-deprecated-declarations -Wno-macro-redefined)
case "${NV_LAB_SANITIZE:-0}" in
 1) flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer);;
 undefined) flags+=(-fsanitize=undefined -fno-omit-frame-pointer);;
esac
objects=()
for source in "$tree"/src/*.c "$tree"/src/dts/*.c; do
 relative=${source#"$tree/"}
 case "$relative" in src/main.c|src/gfx.c|src/text.c|src/ajustes.c|src/nuvem.c|src/s90_lab.c|src/s90_auto.c|src/s90_debug_bridge.c|src/s90c_probe.c) continue;; esac
 objects+=("$obj/${relative//\//_}.o")
done
cc "${flags[@]}" -DNV_TPK "-DNV_LAB_GFX_SOURCE=\"$tree/src/gfx.c\"" "-DNV_LAB_TEXT_SOURCE=\"$tree/src/text.c\"" -c "$lab/outline_reuse.c" -o "$work/probe.o"
cc "${flags[@]}" "$tree/src/ajustes.c" "$tree/src/nuvem.c" "${objects[@]}" "$work/probe.o" \
 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL -o "$work/test"
mkdir "$work/data"
"$work/test" "$work/data" "$tree/deploy/app"
