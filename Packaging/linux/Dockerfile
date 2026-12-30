# Chapter 73f: the oldest Linux that we support. What is built here runs on all newer ones
FROM ubuntu:22.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++ cmake make ninja-build pkg-config xz-utils \
    libgl1-mesa-dev libwayland-dev libxkbcommon-dev wayland-protocols \
    libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
