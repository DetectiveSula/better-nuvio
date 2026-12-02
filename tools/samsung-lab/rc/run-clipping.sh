#!/bin/bash
set -euo pipefail
lab=$(cd "$(dirname "$0")" && pwd)
tree=${1:?RC source};obj=${2:?fresh platform objects}
work=$(mktemp -d /tmp/nuvio-rc-clipping.XXXXXX)
trap 'rm -rf "$work"' EXIT
python3 - "$tree" "$work" <<'PY'
from pathlib import Path
import sys
r,w=map(Path,sys.argv[1:])
s=(r/'src/gfx.c').read_text()
needle='if(!giroOn && !miniAtiva && r.w>0'
assert s.count(needle)==1
s=s.replace(needle,'if(rcFixtureCull && !giroOn && !miniAtiva && r.w>0').replace('{ /* Wholly clipped: no fragment can reach the target. */ }','{ rcFixtureSaved++; /* Test counter only. */ }')
(w/'graphics.inc').write_text('static int rcFixtureCull; static unsigned rcFixtureSaved;\n'+s)
f=(r/'tests/s90_pixels.c').read_text().replace('#include "../src/gfx.c"','#include "graphics.inc"')
f=f.replace('char control[100];snprintf(control,sizeof control,"diag=0&gif=0&index=0&cull=%d&hold=0",deferred);assert(s90_control(control));','rcFixtureCull=deferred;')
f=f.replace('s90_saved_draws()','rcFixtureSaved')
(w/'pixels.c').write_text(f)
PY
flags=(-O1 -g -pthread -I"$tree/src" -I"$work" -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in "$tree"/src/*.c "$tree"/src/dts/*.c;do
 relative=${source#"$tree/"}
 case "$relative" in src/main.c|src/gfx.c|src/ajustes.c|src/nuvem.c)continue;;esac
 objects+=("$obj/${relative//\//_}.o")
done
cc "${flags[@]}" -DNV_TPK -c "$work/pixels.c" -o "$work/pixels.o"
cc "${flags[@]}" "$tree/src/ajustes.c" "$tree/src/nuvem.c" "${objects[@]}" "$work/pixels.o" -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL -o "$work/test"
mkdir "$work/data"
"$work/test" "$work/data"
