# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT
#
# Local reproduction of the CI Linux job (Ubuntu 22.04, GCC): release build + tests,
# VST3 validator, pluginval, then the ASan + UBSan build + tests. The source tree is
# mounted at /src, not copied; the steps live in scripts/ci-linux.sh.
#
#   docker build --platform linux/amd64 -f docker/linux.Dockerfile -t classic-linux .
#   docker run --platform linux/amd64 --rm -v "$PWD":/src \
#       -v classic-linux-build-amd64:/src/build classic-linux
#
# The named volume over /src/build is optional. It keeps the Linux build trees out of the
# host's build/ and makes re-runs incremental. pluginval only ships for x86_64, so an
# arm64 image has no pluginval; run it with explicit stages, e.g.
#   docker run --rm -v "$PWD":/src -v classic-linux-build-arm64:/src/build \
#       classic-linux release validator asan

FROM ubuntu:22.04

ARG DEBIAN_FRONTEND=noninteractive
# CMakePresets.json needs CMake >= 3.25; Ubuntu 22.04 ships 3.22.
ARG CMAKE_VERSION=4.3.6
ARG PLUGINVAL_VERSION=v1.0.4
# sha256 of that release's pluginval_Linux.zip (same pin in .github/workflows/ci.yml).
ARG PLUGINVAL_SHA256=c01c49d8063965c4c2dea8324468336768f5c9139e0b1caebde14c2400b55352
ARG TARGETARCH

# build-essential .. unzip: the build. libasound2, libfontconfig1 and libfreetype6 are
# the shared libraries the pluginval binary (a JUCE app) links, even when run headless.
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential ninja-build git curl unzip ca-certificates \
        libasound2 libfontconfig1 libfreetype6 \
    && rm -rf /var/lib/apt/lists/*

RUN case "$TARGETARCH" in \
        amd64) cmake_arch=x86_64 ;; \
        arm64) cmake_arch=aarch64 ;; \
        *) echo "unsupported TARGETARCH '$TARGETARCH'" >&2; exit 1 ;; \
    esac \
    && curl -fsSL "https://github.com/Kitware/CMake/releases/download/v${CMAKE_VERSION}/cmake-${CMAKE_VERSION}-linux-${cmake_arch}.tar.gz" \
        | tar -xz -C /opt \
    && ln -s "/opt/cmake-${CMAKE_VERSION}-linux-${cmake_arch}/bin/"* /usr/local/bin/ \
    && cmake --version

RUN if [ "$TARGETARCH" = amd64 ]; then \
        curl -fsSL -o /tmp/pluginval.zip \
            "https://github.com/Tracktion/pluginval/releases/download/${PLUGINVAL_VERSION}/pluginval_Linux.zip" \
        && echo "${PLUGINVAL_SHA256}  /tmp/pluginval.zip" | sha256sum --check --strict \
        && unzip -q /tmp/pluginval.zip -d /opt/pluginval \
        && rm /tmp/pluginval.zip \
        && chmod +x /opt/pluginval/pluginval \
        && ln -s /opt/pluginval/pluginval /usr/local/bin/pluginval; \
    else \
        echo "pluginval: no Linux build for $TARGETARCH; skipped"; \
    fi

# The mounted tree belongs to the host user; let git (FetchContent, the SDK) work in it.
RUN git config --system --add safe.directory '*'

WORKDIR /src
ENTRYPOINT ["bash", "/src/scripts/ci-linux.sh"]
