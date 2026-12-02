#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
PLAYER_DURATION_FIXTURE=tests/player_namesake_runtime.c bash tests/player_fonte_duracao.sh
