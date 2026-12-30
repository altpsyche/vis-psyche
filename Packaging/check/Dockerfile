# Chapter 73f: a Linux with nothing but what the start screen of the editor asks for (Chapter 73e)
ARG SYSTEM
FROM $SYSTEM
RUN if command -v apt-get; then apt-get update && apt-get install -y --no-install-recommends cmake make g++ xz-utils; \
    else dnf install -y cmake make gcc-c++ xz tar; fi
