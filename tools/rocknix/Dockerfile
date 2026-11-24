FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    build-essential cmake pkg-config libsdl2-dev liblua5.4-dev \
    && rm -rf /var/lib/apt/lists/*
