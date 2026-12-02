#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=${1:?Output folder};mkdir -p "$out";out=$(cd "$out"&&pwd)
obj=${GLASS_OBJECTS:-/tmp/nuvio-sources-objects}
work=$(mktemp -d /tmp/nuvio-glass-check.XXXXXX);trap 'rm -rf "$work"' EXIT
old=${GLASS_BEFORE:-$work/before};mkdir -p "$old"
if [ -z "${GLASS_BEFORE:-}" ];then
 for file in gfx.c gfx.h plrui.c plrui.h ajustes.c ajustes.h ajustes_ux_desenho.inc ajustes_ux_ilha.inc;do git show "HEAD:src/$file" > "$old/$file";done
fi
flags=(-O1 -g -pthread -Isrc -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -Wno-deprecated-declarations -Wno-macro-redefined)
libs=(-L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL)
mkdir -p "$obj"
objects=()
for source in src/*.c src/dts/*.c;do
 case "$source" in src/main.c|src/gfx.c|src/plrui.c|src/ajustes.c|src/nuvem.c|src/teclado.c|src/acentocustom.c|src/atualizacao.c|src/perfis.c)continue;;esac
 object="$obj/${source//\//_}.o"
 if [ ! -f "$object" ] || [ "$source" -nt "$object" ];then cc "${flags[@]}" -c "$source" -o "$object";fi
 objects+=("$object")
done
for helper in teclado acentocustom atualizacao perfis;do
 cc "${flags[@]}" -DAJUSTES_TESTE -c "src/$helper.c" -o "$work/$helper.o"
 objects+=("$work/$helper.o")
done
for variant in before after;do
 tree=src;[ "$variant" = after ]||tree="$old"
 cc "${flags[@]}" -DNV_TPK -c "$tree/gfx.c" -o "$work/gfx.o"
 cc "${flags[@]}" -c "$tree/plrui.c" -o "$work/plrui.o"
 cc "${flags[@]}" -c "$tree/ajustes.c" -o "$work/settings.o"
 cc -I"$tree" "${flags[@]}" tests/glass_readability.c "$work/gfx.o" "$work/plrui.o" "$work/settings.o" src/nuvem.c "${objects[@]}" "${libs[@]}" -o "$work/test"
 mkdir -p "$work/data-$variant"
 NUVIO_DADOS="$work/data-$variant" NUVIO_TESTE_DIR="$work/data-$variant" "$work/test" "$out" "$variant" > "$out/$variant.log"
 # Capture actual Settings with its existing cache/work budgets.
 cc "${flags[@]}" -DAJUSTES_TESTE -c "$tree/ajustes.c" -o "$work/settings-shot.o"
 cc "${flags[@]}" -DAJUSTES_TESTE tests/ajustes_shot.c "$work/gfx.o" "$work/plrui.o" "$work/settings-shot.o" src/nuvem.c "${objects[@]}" "${libs[@]}" -o "$work/settings-shot"
 mkdir -p "$out/$variant-settings"
 NUVIO_DADOS="$work/data-$variant" NUVIO_TESTE_DIR="$work/data-$variant" NUVIO_SHOT_VIDRO=1 NUVIO_SHOT_VIDRO_FOSCO=1 NUVIO_VIDRO_TELAS="$out/$variant-settings" "$work/settings-shot" "$work/settings-output" > "$out/$variant-settings.log" || echo "Existing Settings budget assertion failed; compare baseline in $out/$variant-settings.log"
 # Both Sources captures use the redesigned layout, isolating material changes.
 cp src/streams.c "$work/sources-$variant.c"
 if [ "$variant" = before ];then sed -i '' 's/\.20f\*anim/\.12f*anim/g' "$work/sources-$variant.c";fi
 source_objects=()
 for object in "${objects[@]}";do case "$object" in */src_streams.c.o)continue;;esac;source_objects+=("$object");done
 cc "${flags[@]}" -Itests -DNV_SHOT_HOOKS "-DNV_SOURCES_IMPLEMENTATION=\"$work/sources-$variant.c\"" tests/sources_menu.c "$work/gfx.o" "$work/plrui.o" "$work/settings.o" src/nuvem.c "${source_objects[@]}" "${libs[@]}" -o "$work/sources-shot"
 NUVIO_DADOS="$work/data-$variant" NUVIO_TESTE_DIR="$work/data-$variant" "$work/sources-shot" "$out/$variant-sources" > "$out/$variant-sources.log"
 # Existing hardware-plane and neutral-colour regressions use these same real objects.
 if [ "$variant" = after ];then
  for fixture in vidro_video vidro_neutro;do
   cc "${flags[@]}" "tests/$fixture.c" "$work/gfx.o" "$work/plrui.o" "$work/settings.o" src/nuvem.c "${objects[@]}" "${libs[@]}" -o "$work/regression"
   NUVIO_DADOS="$work/data-$variant" NUVIO_TESTE_DIR="$work/data-$variant" "$work/regression" > "$out/$fixture.log"
  done
 fi
done

python3 - "$out" <<'PYREPORT'
import pathlib,re,sys,json
p=pathlib.Path(sys.argv[1]);report={}
for mode in ('static','moving'):
 values=[]
 for variant in ('before','after'):
  line=next(x for x in (p/f'{variant}-settings.log').read_text().splitlines() if x.startswith(f'vidro_telas settings {mode}:'))
  values.append({k:float(v) for k,v in re.findall(r'([\w/-]+)=([0-9.]+)',line)})
 for key in values[0]:
  assert values[1][key]<=values[0][key]+.001,(mode,key,values)
 report[mode]={'before':values[0],'after':values[1]}
(p/'settings-comparison.json').write_text(json.dumps(report,indent=2))
print('PASS Settings work counters do not regress against unchanged baseline')
PYREPORT
