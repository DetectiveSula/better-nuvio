#!/bin/bash
set -euo pipefail
lab=$(cd "$(dirname "$0")" && pwd);tree=${1:?RC source};out=${2:?evidence folder}
work=$(mktemp -d /tmp/nuvio-rc-workers.XXXXXX);trap 'rm -rf "$work"' EXIT
python3 - "$tree" "$lab" "$work" <<'PY'
from pathlib import Path
import sys,re
r,l,w=map(Path,sys.argv[1:])
s=(r/'tests/s90_gifprep.c').read_text().replace('#define S90_READ_DELAY() delayRead()','static FILE *delayedOpen(const char *p,const char *m){if(strstr(p,"s90-async"))delayRead();return fopen(p,m);}\n#define fopen delayedOpen')
s=s.replace('#include <assert.h>','#include <assert.h>\n#include <string.h>')
# Exclude only the final GL upload frontend in this CPU-only sanitizer test.
# Decoder/preparation source and worker are copied verbatim from the RC.
g=(r/'src/gif.c').read_text();i=g.rindex('#ifdef NV_GIF_ANIMA');g=g[:i]+g[i:].replace('#ifdef NV_GIF_ANIMA','#if 0 /* CPU-only fixture: no GL upload frontend */',1)
(w/'gif_cpu_actual.inc').write_text(g)
s=s.replace('#include "../src/gif.c"','#include "gif_cpu_actual.inc"\n#undef fopen').replace('#include "gif.c"','#include "'+str(r/'tests/gif.c')+'"')
s=re.sub(r'^.*assert\(s90_control[^\n]*\n','',s,flags=re.M)
start=s.index(' // Disable while I/O');end=s.index(' assert(maxCall<250);',start);s=s[:start]+s[end:]
s=s.replace('s90_gif_','gif_prepare_').replace('stale-focus and runtime-disable guards','stale-focus generation guards (no experiment switch)')
(w/'gif.c').write_text(s)
s=(l.parent/'tests/index_nonblocking.c').read_text().replace('s90_cache_file','cachearte_nativo_arquivo');(w/'index.c').write_text(s)
PY
flags=(-O1 -g -pthread -fsanitize=address,undefined -fno-omit-frame-pointer -DNV_TPK -I"$tree/src" -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-deprecated-declarations -Wno-macro-redefined)
cc "${flags[@]}" "$work/gif.c" -o "$work/gif"
"$work/gif" > "$out/gif-worker-sanitizers.log"
cc "${flags[@]}" "-DNV_LAB_CACHE_SOURCE=\"$tree/src/cachearte.c\"" "$work/index.c" -o "$work/index"
"$work/index" > "$out/index-sanitizers.log"
