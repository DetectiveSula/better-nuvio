#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-host-perf.XXXXXX")
trap 'rm -rf "$work"' EXIT
dotnet_bin="${NUVIO_DOTNET:-$HOME/.dotnet/dotnet}"
for mode in ordinary diagnostic; do
  flags=(); if [ "$mode" = diagnostic ]; then flags=(-p:DefineConstants=NV_PERF_HOST); fi
  DOTNET_CLI_TELEMETRY_OPTOUT=1 "$dotnet_bin" build tests/tpk_lifecycle/TpkLifecycle.csproj -c Release --nologo -v q --source "$work" \
    -p:StartupObject=HostPerfProbe -p:BaseIntermediateOutputPath="$work/$mode/obj/" -p:OutputPath="$work/$mode/bin/" \
    ${flags[@]+"${flags[@]}"} >"$work/build.log" 2>&1 || { cat "$work/build.log"; exit 1; }
  "$dotnet_bin" "$work/$mode/bin/TpkLifecycle.dll"
done
