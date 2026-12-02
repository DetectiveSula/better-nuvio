#!/bin/bash
# As cinco REACOES do Watch Together em cores: os emojis 3D do Microsoft Fluent
# Emoji (licenca MIT, deploy/app/art/icones/fluent/LICENSE). Dono, 30/11/2026:
# o mais parecido com os da Apple que se pode distribuir — os da Apple so podem
# aparecer em aparelho Apple, pela fonte deles.
#
# Baixa os PNG 3D de 256 px do repositorio microsoft/fluentui-emoji e grava
# deploy/app/art/icones/jt_cor_<nome>.png, 128x128 RGBA, desenhados COMO SAO por
# gfx_icone_cor (GFX_ARTE). sips do macOS reduz.
#
# Uso: bash tools/emojis-juntos.sh
set -euo pipefail
cd "$(dirname "$0")/.."
DIR=deploy/app/art/icones
BASE="https://raw.githubusercontent.com/microsoft/fluentui-emoji/main"
mkdir -p "$DIR/fluent"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
um() {   # um <nome> <caminho no repositorio, com %20>
  curl -fsSL "$BASE/$2" -o "$tmp/$1.png"
  sips -z 128 128 "$tmp/$1.png" --out "$DIR/jt_cor_$1.png" >/dev/null
}
um risada  "assets/Face%20with%20tears%20of%20joy/3D/face_with_tears_of_joy_3d.png"
um susto   "assets/Astonished%20face/3D/astonished_face_3d.png"
um coracao "assets/Red%20heart/3D/red_heart_3d.png"
um palmas  "assets/Clapping%20hands/Default/3D/clapping_hands_3d_default.png"
um hein    "assets/Face%20with%20raised%20eyebrow/3D/face_with_raised_eyebrow_3d.png"
curl -fsSL "$BASE/LICENSE" | sed 's/^    //' > "$DIR/fluent/LICENSE"
echo "emojis: $(ls "$DIR"/jt_cor_*.png | wc -l | tr -d ' ') arquivos (Fluent Emoji 3D, MIT)"
