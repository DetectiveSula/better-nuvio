#!/bin/bash
# Reuse already-built platform-service fixtures; no network, TV or TPK build.
set -euo pipefail
lab=$(cd "$(dirname "$0")" && pwd)
tree=${1:?Usage: run-profile-pixels.sh /tmp/prototype-tree /tmp/service-objects}
obj=${2:?Supply the frozen Samsung local fixture object directory}
work=$(mktemp -d /tmp/nuvio-ring-pixels.XXXXXX)
trap 'rm -rf "$work"' EXIT
flags=(-O1 -g -pthread -I"$tree/src" -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-deprecated-declarations -Wno-macro-redefined)
candidate=1
if [ "${NV_LAB_PROFILE_EXPERIMENT:-ring}" = clear ]; then flags+=(-DNV_LAB_FUSED_CLEAR -DNV_LAB_NO_RING); candidate=2; fi
objects=()
for source in "$tree"/src/*.c "$tree"/src/dts/*.c; do
 relative=${source#"$tree/"}
 case "$relative" in src/main.c|src/gfx.c|src/ajustes.c|src/nuvem.c|src/s90_lab.c|src/s90_auto.c|src/s90_debug_bridge.c|src/s90c_probe.c) continue;; esac
 objects+=("$obj/${relative//\//_}.o")
done
# Compile the actual profile consumer too, checking the opt-in path's API.
cc "${flags[@]}" -DNV_LAB_PROFILE_RING -c "$tree/src/psestilos.c" -o "$work/profile.o"
fixture=${NV_LAB_PROFILE_FIXTURE:-profile_ring_pixels.c}
cc "${flags[@]}" -DNV_TPK "-DNV_LAB_GFX_SOURCE=\"$tree/src/gfx.c\"" -c "$lab/$fixture" -o "$work/pixels.o"
cc "${flags[@]}" "$tree/src/ajustes.c" "$tree/src/nuvem.c" "${objects[@]}" "$work/pixels.o" \
 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL -o "$work/pixels"
mkdir "$work/data"
if [ "$fixture" = profile_ring_bench.c ]; then
 for pair in 0 1 2 3 4; do
  if ((pair % 2)); then order=("$candidate" 0); else order=(0 "$candidate"); fi
  for variant in "${order[@]}"; do "$work/pixels" "$work/data" "$variant"; done
 done
else
 "$work/pixels" "$work/data"
fi
