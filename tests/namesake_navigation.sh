#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-namesake-nav.XXXXXX")
trap 'rm -rf "$work"' EXIT
# Compile the actual navigation/cache-key functions, without the GL UI.
python3 - "$work/navigation.inc" <<'PY'
import pathlib, sys
s = pathlib.Path('src/explorar.c').read_text()
a = s.index('static int indicePorImdb(')
b = s.index('\nstatic void trocarModo(', a)
m = pathlib.Path('src/mapa.c').read_text()
c = m.index('static unsigned vizChave(')
d = m.index('\nint mapa_vizinhos_copiar(', c)
pathlib.Path(sys.argv[1]).write_text(s[a:b] + '\n' + m[c:d])
PY
flags=(-std=gnu11 -O1 -g -Wall -Wextra -DNV_MAPA_PURO -Isrc -I"$work")
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc "${flags[@]}" tests/namesake_navigation.c src/mapa.c src/js.c -lm -o "$work/test"
failed=0
for scenario in navigation cache; do
  if "$work/test" "$scenario"; then :; else failed=1; fi
done
exit "$failed"
