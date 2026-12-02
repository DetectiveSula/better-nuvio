#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-namesake-meta.XXXXXX")
trap 'rm -rf "$work"' EXIT
flags=(-std=gnu11 -O1 -g -Wall -Wno-deprecated-declarations -Wno-macro-redefined
       -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -pthread)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc "${flags[@]}" tests/namesake_metadata.c src/catalogo.c src/cwordem.c src/epdata.c \
  src/metaep.c src/cotacat.c src/js.c src/metaprov.c src/colecoes.c src/redeurl.c \
  src/catordem.c src/artefontes.c -o "$work/test"
if [ "$#" -gt 0 ]; then "$work/test" "$1"; exit; fi
failed=0
for scenario in catalogue provider addon cached-addon detail cached-catalog; do
  if "$work/test" "$scenario"; then :; else failed=1; fi
done
exit "$failed"
