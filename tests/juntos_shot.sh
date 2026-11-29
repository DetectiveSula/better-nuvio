#!/bin/bash
# Capturas do Watch Together (tests/juntos_shot.c), em PNG, sem rede. Nao entra
# na suite (*_shot): precisa de janela GL e de olho humano.
#
#   bash tests/juntos_shot.sh /pasta/de/saida
set -eu
export TMPDIR="${TMPDIR:-/tmp}"
cd "$(dirname "$0")/.."
saida="${1:-${TMPDIR%/}/nv-juntos-shots}"
mkdir -p "$saida"
OBJ=${OBJ:-${TMPDIR%/}/nuvio-juntos-shot-obj}
mkdir -p "$OBJ"
NUVIO_DADOS=$(mktemp -d "${TMPDIR%/}/nuvio-juntos-shot.XXXXXX")
export NUVIO_DADOS
trap 'rm -rf "$NUVIO_DADOS"' EXIT
FL="-O1 -g -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -DNV_JUNTOS_TESTE -w"
objs=()
pids=()
for s in src/*.c src/dts/*.c; do
  case "$s" in src/main.c|src/familia_ui.c) continue;; esac
  o="$OBJ/$(basename "$s" .c).o"
  objs+=("$o")
  if [ ! -f "$o" ] || [ "$s" -nt "$o" ] || [ -n "$(find src -name '*.h' -newer "$o" -print -quit)" ]; then
    cc $FL -c "$s" -o "$o" & pids+=($!)
    if [ ${#pids[@]} -ge 10 ]; then wait "${pids[0]}"; pids=("${pids[@]:1}"); fi
  fi
done
wait
cc $FL tests/juntos_shot.c "${objs[@]}" -o "$OBJ/shot" \
  -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL
"$OBJ/shot" "$saida"
