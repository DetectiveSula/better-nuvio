#!/bin/bash
# H.264 SPS reader and level relabel (src/h264sps.h). No network, no FFmpeg.
set -eu
cd "$(dirname "$0")/.."
cc -O1 -g -Wall -Wextra -fsanitize=address,undefined -Isrc tests/h264sps.c -o "${TMPDIR:-/tmp}/nuvio-h264sps"
"${TMPDIR:-/tmp}/nuvio-h264sps"
