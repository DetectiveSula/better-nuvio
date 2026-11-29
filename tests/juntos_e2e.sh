#!/bin/bash
# Watch Together de ponta a ponta (~65 s): a regra da sala (logica.js) num Node
# e duas TVs (juntos.c) com player de mentira. Precisa de Node 22 (ou Docker:
# usa a imagem node:22-alpine quando nao ha `node`).
#
#   bash tests/juntos_e2e.sh
set -eu
export TMPDIR="${TMPDIR:-/tmp}"
cd "$(dirname "$0")/.."
OBJ=${OBJ:-${TMPDIR%/}/nuvio-juntos-shot-obj}
PORTA=${PORTA:-7788}
mkdir -p "$OBJ"
FL="-O1 -g -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -DNV_JUNTOS_TESTE -w"
objs=()
pids=()
for s in src/*.c src/dts/*.c; do
  case "$s" in src/main.c) continue;; esac
  o="$OBJ/$(basename "$s" .c).o"
  objs+=("$o")
  if [ ! -f "$o" ] || [ "$s" -nt "$o" ] || [ -n "$(find src -name '*.h' -newer "$o" -print -quit)" ]; then
    cc $FL -c "$s" -o "$o" & pids+=($!)
    if [ ${#pids[@]} -ge 10 ]; then wait "${pids[0]}"; pids=("${pids[@]:1}"); fi
  fi
done
wait
cc $FL tests/juntos_e2e.c "${objs[@]}" -o "$OBJ/e2e" \
  -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL

log="$OBJ/sala.log"
rm -f "$log"   # o da rodada anterior diria que o anfitriao ja entrou
if command -v node >/dev/null; then
  node tests/juntos_e2e.mjs "$PORTA" >"$log" 2>&1 & srv=$!
  trap 'kill $srv 2>/dev/null || true' EXIT
else
  nome="nuvio-juntos-e2e-$$"
  docker run --rm -d --name "$nome" -p "127.0.0.1:$PORTA:$PORTA" -v "$PWD":/w -w /w node:22-alpine \
    node tests/juntos_e2e.mjs "$PORTA" >/dev/null
  trap 'docker logs "$nome" >"$log" 2>&1 || true; docker rm -f "$nome" >/dev/null 2>&1 || true' EXIT
fi
for i in $(seq 1 50); do nc -z 127.0.0.1 "$PORTA" 2>/dev/null && break; sleep 0.2; done
"$OBJ/e2e" host "$PORTA" > "$OBJ/host.log" 2>&1 & h=$!
# O convidado so entra numa sala que ja existe (o anfitriao abre ao dar play).
for i in $(seq 1 50); do grep -q "entrou nuvio:aaa:2" "$log" 2>/dev/null && break
  [ -n "${nome:-}" ] && docker logs "$nome" 2>/dev/null | grep -q "entrou nuvio:aaa:2" && break; sleep 0.1; done
"$OBJ/e2e" guest "$PORTA" > "$OBJ/guest.log" 2>&1 & g=$!
st=0
wait $h || st=1
wait $g || st=1
grep -h "^\[host\|^\[guest" "$OBJ/host.log" "$OBJ/guest.log" | grep -v "^\[juntos\]"
exit $st
