#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-tpk-poll.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/data/A"
for platform in baseline tpk; do
  flags=(); if [ "$platform" = tpk ]; then flags=(-DNV_TPK); fi
  cc -O2 -g -pthread -Isrc -Itests ${flags[@]+"${flags[@]}"} \
    src/bncodec.c src/bnsettings.c src/js.c src/jsw.c tests/tpk_account_poll.c -o "$work/test"
  "$work/test" "$work/data"
done
