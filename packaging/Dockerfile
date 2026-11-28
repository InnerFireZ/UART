FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build git ca-certificates perl libsdl2-dev \
    crossbuild-essential-arm64 python3 python3-pil \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /work
