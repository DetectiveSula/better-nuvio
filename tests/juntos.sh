#!/bin/bash
# Watch Together: leitor das mensagens da sala e regras do relogio (tests/juntos.c).
set -eu
export TMPDIR="${TMPDIR:-/tmp}"
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc ${flags[@]+"${flags[@]}"} tests/juntos.c -Isrc -o "${TMPDIR%/}/nuvio-juntos-tests" -O1 -g \
  -Wall -Wextra -Wno-unused-function -lm
"${TMPDIR%/}/nuvio-juntos-tests"
