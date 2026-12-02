#!/bin/bash
set -euo pipefail
lab=$(cd "$(dirname "$0")" && pwd)
tree=${1:?Supply improved source tree}
work=$(mktemp -d /tmp/nuvio-outline-policy.XXXXXX)
trap 'rm -rf "$work"' EXIT
python3 - "$tree/src/text.c" "$work/outline_actual.inc" <<'PY'
from pathlib import Path
import sys
text=Path(sys.argv[1]).read_text()
start=text.index('static GfxMini bordaMini;')
end=text.index('static void bordaCacheLimpar(void) {',start)
end=text.index('\n}',end)+2
body=text.index('static void txtBordaSemCache(')
finish=text.index('\nvoid txt_desenhar_tom(',body)
Path(sys.argv[2]).write_text(text[start:end]+'\n'+text[body:finish])
PY
cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
 -I"$work" "$lab/outline_policy.c" -o "$work/test"
"$work/test"
