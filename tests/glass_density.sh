#!/bin/bash
# Exercise the real scalar policy independently of SDL/GPU initialization.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d /tmp/nuvio-glass-density.XXXXXX);trap 'rm -rf "$work"' EXIT
python3 - "$work/policy.c" <<'PY'
import pathlib,sys
s=pathlib.Path('src/gfx.c').read_text()
a=s.index('static float vidroDensidade(float d) {');b=s.index('\n}',a)+2
pathlib.Path(sys.argv[1]).write_text('''#include <assert.h>
#include <math.h>
static float opacity;
static float ajustes_vidro_opacidade(void){return opacity;}
'''+s[a:b]+'''
int main(void){
 for(int o=60;o<=92;o++){
  opacity=o/100.f;assert(vidroDensidade(0)==0);
  float previous=0;
  for(int n=0;n<=12000;n++){
   float d=n/10000.f, out=vidroDensidade(d);
   assert(isfinite(out)&&out>=previous&&out<=.98f);
   if(n)assert(out-previous<.0002f);
   previous=out;
  }
  assert(vidroDensidade(.6f)>=.78f);
 }
 return 0;
}
''')
PY
cc -O1 -fsanitize=address,undefined "$work/policy.c" -o "$work/policy"
"$work/policy"
echo 'PASS glass density: zero, bounds, continuous fades, opacity range (ASan/UBSan)'
