#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} -O1 -g -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  src/artehero.c tests/logo_metadata_stability.c -o /tmp/nuvio-logo-metadata-tests
/tmp/nuvio-logo-metadata-tests
