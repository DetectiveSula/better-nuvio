#!/bin/bash
# Optional software-only smoke test. Installs dependencies in a disposable
# compiler container, not on the Mac or TV. Does not build an app package.
set -euo pipefail
lab=$(cd "$(dirname "$0")" && pwd)
docker run --rm --platform linux/arm/v5 -v "$lab":/probe:ro nuvio-tpk-sdk sh -c '
set -eu
apt-get -qq update >/dev/null 2>&1
apt-get -qq install -y libgl1-mesa-dri libegl-mesa0 xvfb libx11-dev >/dev/null 2>&1
gcc -std=c11 -Wall -Wextra -Werror -O1 -g -I/probe /probe/egl_window.c /probe/egl_window_mesa.c -o /tmp/egl-window -lGLESv2 -lX11 -ldl -lpthread
Xvfb :9 -screen 0 640x360x24 >/tmp/xvfb.log 2>&1 &
xvfb_pid=$!
trap "kill $xvfb_pid" EXIT
sleep 2
DISPLAY=:9 EGL_PLATFORM=x11 LIBGL_ALWAYS_SOFTWARE=1 /tmp/egl-window
'
