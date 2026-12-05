#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-debrid-prefs.XXXXXX")
trap 'rm -rf "$work"' EXIT
flags=(-O1 -g -pthread -Wall -Wextra -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -fsanitize=address,undefined -ffunction-sections -fdata-sections)
if [[ $(uname -s) == Darwin ]]; then flags+=(-Wl,-dead_strip); else flags+=(-Wl,--gc-sections); fi
cc "${flags[@]}" tests/debrid_prefs.c src/stream_parse.c src/fontefiltro.c src/linguas.c src/js.c src/badges.c -o "$work/t"
"$work/t"
