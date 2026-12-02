#!/bin/sh
# Local fixtures only. Loopback socket permission is needed for the HTTP test.
set -eu
LAB_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_DIR=$(CDPATH= cd -- "$LAB_DIR/../.." && pwd)
BUILD_TREE=${1:?Usage: run-local-tests.sh /tmp/isolated-bootstrap-source}
TEST_TMP=$(mktemp -d /tmp/nuvio-samsung-tests.XXXXXX)
trap 'rm -rf "$TEST_TMP"' EXIT
export PYTHONPYCACHEPREFIX="$TEST_TMP/pycache"
python3 -m unittest discover -s "$LAB_DIR/tests" -v
cc -O1 -g -pthread -fsanitize=address,undefined -fno-omit-frame-pointer \
  -DNV_TPK -DNV_SEM_ATUALIZACAO -I"$LAB_DIR/device" -I"$BUILD_TREE/src" \
  -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  "$LAB_DIR/tests/auto_native.c" "$BUILD_TREE/src/s90_lab.c" -o "$TEST_TMP/native"
"$TEST_TMP/native" "$TEST_TMP/simulated-report.json"
cc -O1 -g -pthread -fsanitize=address,undefined -fno-omit-frame-pointer \
  -DNV_TPK -DNV_SEM_ATUALIZACAO -I"$LAB_DIR/device" -I"$BUILD_TREE/src" \
  -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
  "$LAB_DIR/tests/http_native.c" "$BUILD_TREE/src/s90_lab.c" "$LAB_DIR/device/s90_debug_bridge.c" -o "$TEST_TMP/http"
"$TEST_TMP/http"
DOTNET_BIN=${DOTNET_BIN:-"$HOME/.dotnet/dotnet"}
"$DOTNET_BIN" build "$LAB_DIR/tests/DebugHostTests.csproj" \
  -p:BaseIntermediateOutputPath="$TEST_TMP/obj/" -p:OutputPath="$TEST_TMP/bin/"
"$DOTNET_BIN" "$TEST_TMP/bin/DebugHostTests.dll"
