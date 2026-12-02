#!/bin/bash
set -euo pipefail
lab=$(cd "$(dirname "$0")" && pwd)
khronos=${NV_LAB_KHRONOS:-"$HOME/.cache/nuvio-tpk/src/SDL2-2.30.9/src/video/khronos"}
work=$(mktemp -d /tmp/nuvio-egl-contract.XXXXXX)
trap 'rm -rf "$work"' EXIT
cc -std=c11 -O1 -g -Wall -Wextra -Werror -pthread \
 -fsanitize=address,undefined -fno-omit-frame-pointer -I"$khronos" \
 "$lab/egl_window.c" "$lab/test_egl_window.c" -o "$work/test"
"$work/test"
