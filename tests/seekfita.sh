#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
out="${TMPDIR:-/tmp}/nuvio-seekfita"
cc tests/seekfita.c -o "$out" -O1 -g -Wall -lm && "$out"
