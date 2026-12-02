#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-tpk-settings.XXXXXX")
trap 'rm -rf "$work"' EXIT
obj=${TPK_SETTINGS_OBJ:-/tmp/nuvio-tpk-settings-obj}
mkdir -p "$obj" "$work/data"
python3 - "$work/j4-transport.inc" <<'PY'
from pathlib import Path
import sys
s = Path('tests/settings_stage_i_transport.c').read_text().split('int main(int argc,char **argv)')[0]
Path(sys.argv[1]).write_text(s.replace('#include "../src/ajustes.c"', '#include "ajustes.c"'))
PY
probe_flags=(-DNV_TPK)
if [ "${TPK_SETTINGS_BASELINE:-0}" = 1 ]; then
  # Rebuild the committed adapter alongside today's platform services, so the
  # same offline probe can be repeated before/after without a checkout change.
  git show 757168708:src/ajustes.c > "$work/ajustes.c"
  git show 757168708:src/ajustes_better.inc > "$work/ajustes_better.inc"
  probe_flags+=(-DTPK_PERF_BASELINE)
fi
flags=(-O2 -g -pthread -Isrc -Itests -I"$work" -I/opt/homebrew/include -I/opt/homebrew/include/SDL2
       -Wno-deprecated-declarations -Wno-macro-redefined)
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ajustes.c|src/nuvem.c) continue;; esac
  extra=(); suffix=""
  if [ "$source" = src/bnaccount.c ]; then extra=(-DNV_TPK); suffix=-tpk; fi
  sources+=("$obj/$(echo "$source" | tr / _)$suffix.o")
  if [ ! -f "${sources[${#sources[@]}-1]}" ] || [ "$source" -nt "${sources[${#sources[@]}-1]}" ] ||
     [ -n "$(find src \( -name '*.h' -o -name '*.inc' \) -newer "${sources[${#sources[@]}-1]}" -print -quit)" ]; then
    cc "${flags[@]}" ${extra[@]+"${extra[@]}"} -c "$source" -o "${sources[${#sources[@]}-1]}"
  fi
done
cc "${flags[@]}" "${probe_flags[@]}" tests/tpk_settings_perf.c "${sources[@]}" -o "$work/test" \
   -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL
"$work/test" "$work/data"
