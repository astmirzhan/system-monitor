# Ubuntu desktop-less image that builds the monitor and shows it in a browser
# through noVNC. Used by scripts/run-linux-in-docker.sh to try the app on macOS.
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        g++ make libsdl2-dev libgl1-mesa-dri xvfb x11vnc novnc websockify \
        procps net-tools \
    && rm -rf /var/lib/apt/lists/*
COPY docker/entrypoint.sh /entrypoint.sh
EXPOSE 6080
ENTRYPOINT ["/bin/bash", "/entrypoint.sh"]
