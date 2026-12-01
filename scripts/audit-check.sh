#!/usr/bin/env bash
# Prints the app's values next to the commands the auditor runs.
# Works on Linux and macOS.
set -e
cd "$(dirname "$0")/.."

FLAGS="-std=c++11 -Iimgui/lib -Iimgui/lib/backend -Iimgui/lib/gl3w -DIMGUI_IMPL_OPENGL_LOADER_GL3W $(sdl2-config --cflags)"
if [ "$(uname -s)" = "Darwin" ]; then
    c++ $FLAGS tests/dump.cpp common.cpp system_macos.cpp mem_macos.cpp network_macos.cpp \
        -framework IOKit -framework CoreFoundation -o tests/dump
else
    g++ $FLAGS tests/dump.cpp common.cpp system.cpp mem.cpp network.cpp -o tests/dump
fi

echo "===== app values ====="
./tests/dump
echo
echo "===== who ====="; who || true
echo "===== hostname ====="; hostname

if [ "$(uname -s)" = "Darwin" ]; then
    echo "===== top: Processes / PhysMem ====="; top -l 1 -n 0 | grep -E "Processes|PhysMem"
    echo "===== sysctl machdep.cpu.brand_string ====="; sysctl -n machdep.cpu.brand_string
    echo "===== sysctl vm.swapusage ====="; sysctl vm.swapusage
    echo "===== df -h / ====="; df -h /
    echo "===== ifconfig (IPv4) ====="; ifconfig | grep -E "^[a-z0-9]|inet " | grep -B1 "inet " | grep -v -- "--" || true
    echo "===== netstat -ib (link rows) ====="; netstat -ib | awk 'NR==1 || /<Link#/'
else
    echo "===== top: Tasks ====="; top -bn1 | grep -m1 Tasks
    echo "===== /proc/cpuinfo: model name ====="; grep -m1 "model name" /proc/cpuinfo || echo "(no model name field on this CPU)"
    echo "===== free -h ====="; free -h
    echo "===== df -h / ====="; df -h /
    echo "===== ifconfig / ip -4 addr ====="; { ifconfig 2>/dev/null || ip -4 addr 2>/dev/null || true; } | grep -E "^[a-z0-9]|inet " || true
    echo "===== /proc/net/dev ====="; cat /proc/net/dev
fi
