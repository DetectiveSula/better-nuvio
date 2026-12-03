#!/bin/bash
# The ported thumbnail engine on real H.264/HEVC files (MOV and MKV).
# Needs a host static FFmpeg with the thumbnail set plus the matroska muxer:
#   NUVIO_DTS_HOST_MUXERS=matroska,mov,mp4 NUVIO_DTS_MINIATURAS=1 \
#     bash tools/build-dts-ffmpeg.sh host <prefix>
# then: NUVIO_MINI_FF=<prefix> bash tests/miniatura_motor.sh
set -eu
cd "$(dirname "$0")/.."
FF="${NUVIO_MINI_FF:?set NUVIO_MINI_FF to a host FFmpeg prefix (see the header)}"
out="${TMPDIR:-/tmp}/nuvio-miniatura-motor"
mkdir -p "$out"
[ -s "$out/h264.mov" ] || swift tests/miniatura_fixture.swift "$out/h264.mov" h264
[ -s "$out/hevc.mov" ] || swift tests/miniatura_fixture.swift "$out/hevc.mov" hevc
cc -O1 -g -Wall -DNV_MINIATURAS=1 -DNV_MINI_FFMPEG -I"$FF/include" tests/miniatura_motor.c src/miniatura_motor.c \
  "$FF/lib/libavformat.a" "$FF/lib/libavcodec.a" "$FF/lib/libavutil.a" \
  $( [ -f "$FF/lib/libswresample.a" ] && echo "$FF/lib/libswresample.a" ) \
  -lz -lm -lbz2 -liconv -framework CoreFoundation -framework CoreVideo -framework VideoToolbox -framework CoreMedia -framework Security \
  -o "$out/teste"
"$out/teste" "$out/h264.mov" "$out/hevc.mov" "$out"
