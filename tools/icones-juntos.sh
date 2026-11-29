#!/bin/bash
# Icones do WATCH TOGETHER (juntos.c / juntosui.c): os dois das faixas do
# player. As reacoes sao emojis em cores: tools/emojis-juntos.sh.
#
# Gera deploy/app/art/icones/juntos/<nome>.svg (fonte) e
# deploy/app/art/icones/jt_<nome>.png, 128x128, BRANCO sobre transparente (forma
# no alfa: gfx_icone tinge pelo alfa), pelo sips do macOS: 512 e reduzido.
#
# Uso: bash tools/icones-juntos.sh
set -euo pipefail
cd "$(dirname "$0")/.."
DIR=deploy/app/art/icones
mkdir -p "$DIR/juntos"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
um() {
  printf '<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 24 24" fill="none" stroke="#ffffff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">%s</svg>\n' "$2" > "$DIR/juntos/$1.svg"
  sips -s format png "$DIR/juntos/$1.svg" --out "$tmp/$1.png" >/dev/null
  sips -z 128 128 "$tmp/$1.png" --out "$DIR/jt_$1.png" >/dev/null
}
# Lucide hourglass e fast-forward (ISC, deploy/app/art/icones/lucide/LICENSE).
um ampulheta '<path d="M5 22h14"/><path d="M5 2h14"/><path d="M17 22v-4.172a2 2 0 0 0-.586-1.414L12 12l-4.414 4.414A2 2 0 0 0 7 17.828V22"/><path d="M7 2v4.172a2 2 0 0 0 .586 1.414L12 12l4.414-4.414A2 2 0 0 0 17 6.172V2"/>'
um avancar '<polygon points="13 19 22 12 13 5 13 19"/><polygon points="2 19 11 12 2 5 2 19"/>'
echo "juntos: $(ls "$DIR"/jt_*.png | wc -l | tr -d ' ') icones"
