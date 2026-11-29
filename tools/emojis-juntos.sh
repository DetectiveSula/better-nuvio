#!/bin/bash
# As cinco REACOES do Watch Together EM CORES (dono, 29/11/2026: "make emojis
# coloured"). Desenho proprio, flat, no espirito dos emojis — nao e copia de
# nenhum conjunto (Apple/Google/Twemoji). As versoes de traco (jt_<nome>.png,
# tools/icones-juntos.sh) continuam para onde o icone e tingido.
#
# Gera deploy/app/art/icones/juntos/cor_<nome>.svg (fonte) e
# deploy/app/art/icones/jt_cor_<nome>.png, 128x128 RGBA, desenhado COMO E por
# gfx_icone_cor (GFX_ARTE: o RGB vale, nao so o alfa). sips do macOS: 512 e
# reduzido.
#
# Uso: bash tools/emojis-juntos.sh
set -euo pipefail
cd "$(dirname "$0")/.."
DIR=deploy/app/art/icones
mkdir -p "$DIR/juntos"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
um() {
  printf '<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 64 64">%s</svg>\n' "$2" > "$DIR/juntos/cor_$1.svg"
  sips -s format png "$DIR/juntos/cor_$1.svg" --out "$tmp/$1.png" >/dev/null
  sips -z 128 128 "$tmp/$1.png" --out "$DIR/jt_cor_$1.png" >/dev/null
}
# Rosto: disco amarelo com um degrade suave e borda um tom abaixo.
ROSTO='<defs><radialGradient id="r" cx="0.38" cy="0.32" r="0.75"><stop offset="0" stop-color="#FFE27A"/><stop offset="0.6" stop-color="#FFC93C"/><stop offset="1" stop-color="#F4A920"/></radialGradient></defs><circle cx="32" cy="32" r="29" fill="url(#r)" stroke="#D98E10" stroke-width="1.5"/>'
TINTA='#4A2A0E'

# Risada: olhos fechados em arco, boca aberta com lingua, lagrimas de rir.
um risada "$ROSTO"'
<path d="M17 25 q5 -6 10 0" fill="none" stroke="'$TINTA'" stroke-width="3.2" stroke-linecap="round"/>
<path d="M37 25 q5 -6 10 0" fill="none" stroke="'$TINTA'" stroke-width="3.2" stroke-linecap="round"/>
<path d="M15 34 h34 q-2 17 -17 17 q-15 0 -17 -17 z" fill="'$TINTA'"/>
<path d="M18 35 h28 q-0.5 4 -2 6 h-24 q-1.5 -2 -2 -6 z" fill="#FFFFFF"/>
<path d="M24 47 q8 -7 16 0 q-3 3 -8 3.6 q-5 -0.6 -8 -3.6 z" fill="#F0606E"/>
<path d="M10 27 q-3 6 0 10 q3 2 5 -1 q1 -4 -5 -9 z" fill="#5BC0F8"/>
<path d="M54 27 q3 6 0 10 q-3 2 -5 -1 q-1 -4 5 -9 z" fill="#5BC0F8"/>'

# Susto: olhos grandes e redondos, sobrancelhas altas, boca em O.
um susto "$ROSTO"'
<path d="M15 17 q5 -4 11 -1" fill="none" stroke="'$TINTA'" stroke-width="2.6" stroke-linecap="round"/>
<path d="M38 16 q6 -3 11 1" fill="none" stroke="'$TINTA'" stroke-width="2.6" stroke-linecap="round"/>
<ellipse cx="22" cy="27" rx="6" ry="7" fill="#FFFFFF" stroke="'$TINTA'" stroke-width="1.6"/>
<ellipse cx="42" cy="27" rx="6" ry="7" fill="#FFFFFF" stroke="'$TINTA'" stroke-width="1.6"/>
<circle cx="22" cy="28" r="3" fill="'$TINTA'"/>
<circle cx="42" cy="28" r="3" fill="'$TINTA'"/>
<ellipse cx="32" cy="45" rx="6.5" ry="8" fill="'$TINTA'"/>
<ellipse cx="32" cy="48" rx="4" ry="3" fill="#C9485A"/>'

# Amei: coracao vermelho com brilho.
um coracao '<defs><linearGradient id="c" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#FF6B81"/><stop offset="1" stop-color="#E0243F"/></linearGradient></defs>
<path d="M32 56 C 12 42 4 32 4 21 C 4 12 11 6 19 6 C 25 6 29.5 9.5 32 14 C 34.5 9.5 39 6 45 6 C 53 6 60 12 60 21 C 60 32 52 42 32 56 Z" fill="url(#c)" stroke="#B5182F" stroke-width="1.5"/>
<path d="M14 15 q4 -5 10 -3" fill="none" stroke="#FFFFFF" stroke-opacity="0.75" stroke-width="3.2" stroke-linecap="round"/>'

# Palmas: duas maos amarelas se encontrando, com tracos de movimento.
um palmas '<g stroke="#C9800E" stroke-width="1.5" stroke-linejoin="round">
<path d="M14 54 q-7 -9 -4 -22 l3 -12 q1 -3 4 -2.5 q2.5 0.7 2 3.5 l-1.5 8 l8 -15 q1.5 -2.6 4.2 -1.6 q2.6 1 1.6 3.8 l-6 13 l9 -12 q1.8 -2.3 4.3 -1 q2.3 1.4 0.8 3.8 l-9 13 l7 -6 q2 -1.7 4 -0.2 q2 1.6 0.4 3.7 q-7 9 -12 14 q-7 7 -16 4 z" fill="#FFC93C"/>
<path d="M30 58 q-6 -4 -5 -12 l9 -16 q1.4 -2.6 4.1 -1.6 q2.6 1.1 1.4 3.7 l-4 8 l9 -12 q1.8 -2.3 4.2 -0.9 q2.3 1.5 0.7 3.8 l-7 10 l8 -8 q2 -1.8 4 -0.2 q1.9 1.7 0.1 3.7 l-7 8 l5 -3 q2.2 -1.2 3.6 0.6 q1.3 1.9 -0.6 3.5 q-8 7 -14 10 q-6 3 -12.5 -0.6 z" fill="#FFD966"/>
</g>
<g stroke="#F4A920" stroke-width="2.6" stroke-linecap="round" fill="none">
<path d="M46 9 l3 -5"/><path d="M52 14 l5 -3"/><path d="M40 7 l0.6 -5"/></g>'

# Hein?: rosto com uma sobrancelha erguida, boca de lado e um ? azul.
um hein "$ROSTO"'
<path d="M15 20 q5 -2 10 0" fill="none" stroke="'$TINTA'" stroke-width="2.6" stroke-linecap="round"/>
<path d="M37 16 q6 -5 12 -1" fill="none" stroke="'$TINTA'" stroke-width="2.6" stroke-linecap="round"/>
<circle cx="21" cy="27" r="3.4" fill="'$TINTA'"/>
<circle cx="43" cy="26" r="3.4" fill="'$TINTA'"/>
<path d="M22 45 q8 -4 19 -1" fill="none" stroke="'$TINTA'" stroke-width="3" stroke-linecap="round"/>
<circle cx="51" cy="51" r="11" fill="#2F7CF6" stroke="#FFFFFF" stroke-width="2"/>
<path d="M47.4 47.6 q0.6 -4 3.8 -4 q3.6 0 3.6 3.3 q0 2.3 -2.4 3.3 q-1.3 0.6 -1.3 2.2" fill="none" stroke="#FFFFFF" stroke-width="2.6" stroke-linecap="round"/>
<circle cx="51.1" cy="56.8" r="1.6" fill="#FFFFFF"/>'

echo "emojis: $(ls "$DIR"/jt_cor_*.png | wc -l | tr -d ' ') arquivos"
