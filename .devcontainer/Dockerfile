FROM ubuntu:26.04
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential ca-certificates clang clang-tidy \
    clang-format clangd cmake gdb git libclang-rt-dev ninja-build openssh-client python3 python3-venv \
    libglfw3-dev libgl1-mesa-dri libglx-mesa0 mesa-utils \
    && rm -rf /var/lib/apt/lists/*
USER ubuntu
WORKDIR /workspaces/MAVSentinel
