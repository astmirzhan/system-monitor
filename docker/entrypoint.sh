#!/usr/bin/env bash
# Builds the project from /src and serves the app window on port 6080.
set -e
rm -rf /app && cp -r /src /app && cd /app
make clean >/dev/null
make -j"$(nproc)" 2>&1 | tail -1

export DISPLAY=:1
Xvfb :1 -screen 0 1280x720x24 >/dev/null 2>&1 &
sleep 1
x11vnc -display :1 -nopw -forever -shared -quiet -rfbport 5900 >/dev/null 2>&1 &
websockify --web /usr/share/novnc 6080 localhost:5900 >/dev/null 2>&1 &

echo
echo "Open http://localhost:6080/vnc.html?autoconnect=1&resize=scale"
echo "Press Ctrl+C to stop."
# Restart the app if its window gets closed.
while true; do ./monitor >/dev/null 2>&1 || true; sleep 1; done
