#!/bin/bash
# Progress rows from one sync: written once on the .tpk, per row elsewhere.
set -eu
cd "$(dirname "$0")/.."
TMPDIR="${TMPDIR:-/tmp}"; TMPDIR="${TMPDIR%/}"
flags=(-O1 -g -Wall -Wextra -Isrc -Wno-macro-redefined -Wno-deprecated-declarations)
cc "${flags[@]}" src/progresso.c tests/prog_lote.c -o "$TMPDIR/nuvio-prog-lote"
cc "${flags[@]}" -DNV_TPK src/progresso.c tests/prog_lote.c -o "$TMPDIR/nuvio-prog-lote-tpk"
"$TMPDIR/nuvio-prog-lote" "$TMPDIR/nuvio-prog-lote.txt"
"$TMPDIR/nuvio-prog-lote-tpk" "$TMPDIR/nuvio-prog-lote.txt"
