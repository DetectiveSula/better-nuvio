#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-aio-identity.XXXXXX")
trap 'rm -rf "$work"' EXIT
flags=(-std=gnu11 -O1 -g -Wall -Wextra -pthread -Isrc -I/opt/homebrew/include
       -I/opt/homebrew/include/SDL2 -ffunction-sections -fdata-sections)
case "$(uname -s)" in Darwin) flags+=(-Wl,-dead_strip);; *) flags+=(-Wl,--gc-sections);; esac
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc "${flags[@]}" tests/aio_stream_identity.c src/addons.c src/stream_parse.c src/fontefiltro.c \
  src/linguas.c src/badges.c src/catalogo.c src/progresso.c src/idcanal.c src/fontefalha.c \
  src/addonstats.c src/js.c -o "$work/test"
if [ "$#" -gt 0 ]; then "$work/test" "$1"; exit; fi
failed=0
for scenario in envelope per-stream missing episode mapped mapped-wrong cache-switch; do
  if "$work/test" "$scenario"; then :; else failed=1; fi
done
exit "$failed"
