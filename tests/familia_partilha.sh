#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-family-sharing.XXXXXX")
trap 'rm -rf "$work"' EXIT
for platform in shared samsung android; do
  flags=();case "$platform" in samsung) flags=(-DNV_TPK);; android) flags=(-DNV_ANDROID);;esac
  cc -O1 -g -pthread -fsanitize=address,undefined -fno-omit-frame-pointer -Isrc \
    -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 ${flags[@]+"${flags[@]}"} \
    src/familia.c src/js.c tests/familia_partilha.c -o "$work/test"
  "$work/test"
done
cc -O1 -g -pthread -fsanitize=address,undefined -fno-omit-frame-pointer -DNV_PERFIL_SESSAO_FORTE \
  -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  src/familia.c src/familia_rede.c src/js.c tests/familia_partilha_rede.c -o "$work/transport"
"$work/transport"
