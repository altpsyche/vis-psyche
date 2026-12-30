# Chapter 73f: the compiler of Visual Studio 2022 on Linux. Wine runs it, and msvc-wine downloads it from Microsoft
FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    wine wine64 cmake ninja-build python3 msitools ca-certificates git curl unzip

ARG ACCEPT_MICROSOFT_LICENSE=no
RUN test "$ACCEPT_MICROSOFT_LICENSE" = yes \
    && git clone --quiet https://github.com/mstorsjo/msvc-wine.git /opt/msvc-wine \
    && cd /opt/msvc-wine && git checkout --quiet 38ecd7f1e1d8a0d247e68e1c35499ae089b4fe02 \
    && python3 vsdownload.py --accept-license --major 17 --msvc-version 17.14 --architecture x64 --only-host yes \
        --with-atl no --with-mfc no --with-asan no --with-dia no --dest /msvc \
    && sh install.sh /msvc

# For the tests: they are programs for Windows, and start a CMake for Windows
RUN mkdir /tools && cd /tools \
    && curl -sSLO https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-windows-x86_64.zip \
    && curl -sSLO https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip \
    && echo "d163cd3ab4959b0a53fa8988f2ddbd2e6c501658201e6a154386bad9dbe4f836  cmake-3.31.6-windows-x86_64.zip" | sha256sum --check \
    && echo "f550fec705b6d6ff58f2db3c374c2277a37691678d6aba463adcbb129108467a  ninja-win.zip" | sha256sum --check \
    && unzip -q cmake-3.31.6-windows-x86_64.zip && mv cmake-3.31.6-windows-x86_64 cmake \
    && unzip -q ninja-win.zip -d cmake/bin && rm ./*.zip
