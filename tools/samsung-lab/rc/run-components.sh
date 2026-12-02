#!/bin/bash
set -euo pipefail
lab=$(cd "$(dirname "$0")" && pwd)
tree=${1:?Supply RC source};out=${2:?Supply results directory}
mkdir -p "$out"
work=$(mktemp -d /tmp/nuvio-rc-components.XXXXXX)
trap 'rm -rf "$work"' EXIT
cc -O1 -g -pthread -fsanitize=address,undefined -fno-omit-frame-pointer \
 -DNV_TPK -DNV_SEM_ATUALIZACAO -I"$tree/src" "$lab/update_http.c" "$tree/src/debug_update_bridge.c" -o "$work/http"
"$work/http" > "$out/update-http-sanitizers.log"
python3 - "$tree" "$lab" "$work" <<'PY'
from pathlib import Path
import sys
tree,lab,work=map(Path,sys.argv[1:])
text=(tree/'src/tpk.c').read_text();start=text.index('void tpk_gl_trocar(void) {');end=text.index('\nvoid *tpk_gl_corrente(',start)
probe='''#include <assert.h>
#include <stdio.h>
typedef int EGLDisplay;typedef int EGLSurface;typedef int EGLContext;
static int phase,turns,dpy=1,sup=2,ctx=3;
#define EGL_NO_SURFACE 0
#define EGL_NO_CONTEXT 0
static int eglMakeCurrent(int d,int a,int b,int c){assert(d==dpy&&a==b);if(!c){assert(phase==0);phase=1;}else{assert(phase==2&&c==ctx&&a==sup);phase=0;}return 1;}
static void appEsperaVez(int sent){assert(sent&&phase==1);phase=2;turns++;}
'''+text[start:end]+'''
int main(void){for(int i=0;i<1000;i++)tpk_gl_trocar();assert(turns==1000&&!phase);puts("PASS: actual RC EGL release/handoff/reacquire order for 1000 frames, without profiling clocks");}
'''
(work/'pacing.c').write_text(probe)
hosttests=lab.parent/'tests/DebugHostTests.cs'
(work/'NuGet.Config').write_text('<configuration><packageSources><clear/></packageSources></configuration>')
(work/'Host.csproj').write_text('<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net8.0</TargetFramework><EnableDefaultCompileItems>false</EnableDefaultCompileItems><DefineConstants>NV_API11;NV_DEBUG_UPDATE_HOST</DefineConstants></PropertyGroup><ItemGroup><Compile Include="'+str(hosttests)+'"/><Compile Include="'+str(tree/'tizen-tpk/DebugUpdates.cs')+'"/></ItemGroup></Project>')
PY
cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined "$work/pacing.c" -o "$work/pacing"
"$work/pacing" > "$out/pacing-sanitizers.log"
DOTNET_CLI_TELEMETRY_OPTOUT=1 "$HOME/.dotnet/dotnet" build "$work/Host.csproj" --configfile "$work/NuGet.Config" -c Release --nologo -v q > "$out/update-host-build.log" 2>&1
"$HOME/.dotnet/dotnet" "$work/bin/Release/net8.0/Host.dll" > "$out/update-host.log"
