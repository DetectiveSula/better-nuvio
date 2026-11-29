#!/bin/bash
# Item "tmdb:" busca fontes tambem pelo IMDb (addons.c real, rede falsa).
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-addons-tmdb-imdb.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-O1 -g -Isrc -pthread -I/opt/homebrew/include -I/opt/homebrew/include/SDL2
       -Wall -Wextra -ffunction-sections -fdata-sections)
if [ "$(uname -s)" = Darwin ]; then flags+=(-Wl,-dead_strip); else flags+=(-Wl,--gc-sections); fi
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc "${flags[@]}" tests/addons_tmdb_imdb.c src/addons.c src/idcanal.c src/fontefalha.c src/addonstats.c src/js.c -o "$dir/teste"
"$dir/teste"
