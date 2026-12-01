#!/usr/bin/env bash
# Runs the Linux build on macOS: Docker builds it in Ubuntu and shows the window
# in the browser at http://localhost:6080 (noVNC).
set -e
cd "$(dirname "$0")/.."

if ! docker info >/dev/null 2>&1; then
    if command -v colima >/dev/null; then
        echo "Starting colima..."
        colima start
    else
        echo "Docker is not running. Start Docker Desktop or colima first." >&2
        exit 1
    fi
fi

docker build -t system-monitor-demo -f docker/Dockerfile .
( sleep 8; open "http://localhost:6080/vnc.html?autoconnect=1&resize=scale" ) &
# --pid=host shows every process of the Linux VM in the table, not just the container's.
docker run --rm -it --init --pid=host -p 6080:6080 -v "$PWD":/src:ro system-monitor-demo
