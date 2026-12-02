#!/bin/bash
# Local only. Requires macOS SDL/OpenGL; no devices, accounts or installation.
# SANITIZE=1 enables UBSan (SDL+ASan startup is a separate known host limitation).
set -euo pipefail
cd "$(dirname "$0")/.."
for mode in desktop NV_ANDROID NV_WEBOS NV_TPK __EMSCRIPTEN__; do
  cc -Isrc -D"$mode" tests/tv_device_boundary.c -o "/tmp/nuvio-boundary-$mode"
  "/tmp/nuvio-boundary-$mode"
done
export REFINE_FLAGS="${REFINE_FLAGS:-}"
if [ "${SANITIZE:-0}" = 1 ]; then
  export REFINE_FLAGS="$REFINE_FLAGS -fsanitize=undefined -fno-sanitize-recover=undefined"
  export REFINE_OBJ=/tmp/nuvio-refine-ubsan-objects
fi
python3 tests/tv_refinements_build.py tests/tv_readability.c tests/tv_logo_retention.c
/tmp/nuvio-refine-tv_readability
/tmp/nuvio-refine-tv_logo_retention
