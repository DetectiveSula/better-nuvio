#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-tpk-pacing.XXXXXX")
trap 'rm -rf "$work"' EXIT
python3 - "$work/tpk-pacing.inc" <<'PY'
from pathlib import Path
import sys
s = Path('src/tpk.c').read_text()
start = s.index('static struct { Uint64 sum[3]')
Path(sys.argv[1]).write_text(s[start:s.index('\nvoid *tpk_gl_corrente(', start)])
s = Path('src/main.c').read_text()
start = s.index('if (!nvPrimeiroQuadroFeito) arranque_etapa("primeiro SwapWindow")')
end = s.index('swapint_marca(', start)
assert s.index('entradaTroca();', start, end) < s.index('SDL_GL_SwapWindow(win);', start, end)
PY
cc -O2 -Wall -Wextra -Werror -I"$work" tests/tpk_pacing.c -o "$work/test"
"$work/test"
