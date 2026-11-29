#!/bin/bash
# Publica o nuvio-juntos (Watch Together, servidor/juntos) e confere no ar.
#
#   bash tools/juntos-publicar.sh
#
# UM WORKER SO (29/11/2026): ele mesmo confere o login do Nuvio, guarda as
# salas da Familia e assina os bilhetes (src/conta.js). Nada de banco, nada do
# nuvio-recomendacoes. Na primeira vez o script cria o segredo SALA_SEGREDO
# sozinho (aleatorio, so o Worker conhece). No fim imprime o endereco para o
# local.properties:  NUVIO_JUNTOS_API_URL=https://nuvio-juntos.<voce>.workers.dev
#
# SO ESTE SCRIPT PUBLICA O nuvio-juntos, e so de dentro desta arvore: ele
# confere que o wrangler.toml usado e o de servidor/juntos (nome, Durable
# Objects, sem [assets]) antes de qualquer deploy — a licao do
# vidaa-publicar.sh e da queda da VIDAA de 06/10.
#
#   --segredo   troca o segredo por um novo (derruba as salas abertas)
set -euo pipefail
cd "$(dirname "$0")/.."

DIR=servidor/juntos
W="$DIR/node_modules/.bin/wrangler"
CFG="$DIR/wrangler.toml"

grep -q '^name = "nuvio-juntos"$' "$CFG" || { echo "juntos-publicar.sh: $CFG nao e o do nuvio-juntos" >&2; exit 1; }
grep -q 'class_name = "Sala"' "$CFG" || { echo "juntos-publicar.sh: falta o Durable Object Sala" >&2; exit 1; }
grep -q 'class_name = "Familia"' "$CFG" || { echo "juntos-publicar.sh: falta o Durable Object Familia" >&2; exit 1; }
if grep -qE '^\[assets\]|^\[\[services\]\]' "$CFG"; then
  echo "juntos-publicar.sh: [assets] ou [[services]] no nuvio-juntos — recusado" >&2; exit 1
fi
command -v node >/dev/null || { echo "juntos-publicar.sh: precisa do Node (brew install node)" >&2; exit 1; }
[ -x "$W" ] || (cd "$DIR" && npm install --no-audit --no-fund)

echo "== testes"
(cd "$DIR" && node --test teste-logica.mjs teste-conta.mjs)

echo "== publicando"
saida=$("$W" deploy --config "$CFG" 2>&1 | tee /dev/stderr)
URL=$(printf '%s\n' "$saida" | grep -oE 'https://nuvio-juntos\.[A-Za-z0-9-]+\.workers\.dev' | head -1)
[ -n "$URL" ] || { echo "juntos-publicar.sh: nao achei o endereco workers.dev na saida do deploy" >&2; exit 1; }

novo() { openssl rand -hex 32 | tr -d '\n' | "$W" secret put SALA_SEGREDO --config "$CFG" >/dev/null; }
if [ "${1:-}" = "--segredo" ]; then
  echo "== segredo novo"; novo
elif ! "$W" secret list --config "$CFG" 2>/dev/null | grep -q '"SALA_SEGREDO"'; then
  echo "== primeira vez: criando o segredo"; novo
fi

for i in 1 2 3 4 5 6; do
  curl -fsS "$URL/saude" 2>/dev/null | grep -q '"ok":1' && break
  [ "$i" = 6 ] && { echo "juntos-publicar.sh: ERRO — $URL/saude nao responde" >&2; exit 1; }
  sleep 5
done
# Sem login a rota responde 401; 503 e o segredo faltando — ou ainda chegando:
# o segredo novo leva alguns segundos para valer.
for i in $(seq 1 12); do
  st=$(curl -s -o /dev/null -w '%{http_code}' "$URL/v1/sala/familia")
  [ "$st" = 401 ] && break
  [ "$i" = 12 ] && { echo "juntos-publicar.sh: ERRO — /v1/sala/familia deu $st (esperava 401)" >&2; exit 1; }
  sleep 5
done

echo
echo "juntos-publicar.sh: nuvio-juntos no ar em $URL"
echo "No local.properties:  NUVIO_JUNTOS_API_URL=$URL"
