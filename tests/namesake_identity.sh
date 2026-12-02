#!/bin/bash
# Shared-core content identity, history, navigation, metadata and cache checks.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-namesake.XXXXXX")
trap 'rm -rf "$work"' EXIT
flags=(-std=gnu11 -O1 -g -pthread -Isrc -ffunction-sections -fdata-sections)
case "$(uname -s)" in Darwin) flags+=(-Wl,-dead_strip);; *) flags+=(-Wl,--gc-sections);; esac
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc "${flags[@]}" tests/namesake_playback.c src/catalogo.c src/proximo.c -o "$work/episodes"
"$work/episodes"
cc "${flags[@]}" tests/namesake_idbase.c -o "$work/idbase"
"$work/idbase"
for script in player_namesake_runtime player_foracache aio_stream_identity stream_identity namesake_metadata namesake_navigation metaprov mapa progresso syncprog proximo \
              addons_tmdb_imdb fontecache_vod title_identity524 detalheanime trakt_episode_identity_512; do
  bash "tests/$script.sh"
done
