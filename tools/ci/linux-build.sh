#!/bin/sh
# Builds and tests the project like the Linux CI job (.github/workflows/test-build.yml):
# Ubuntu, the `release` preset, gcc or clang. Needs a running docker daemon.
#
#   tools/ci/linux-build.sh [gcc|clang]
#
# vcpkg downloads and the build tree live in docker volumes, so only the first run is slow.
set -eu

COMPILER="${1:-gcc}"
case "$COMPILER" in
  gcc) CC=gcc; CXX=g++ ;;
  clang) CC=clang; CXX=clang++ ;;
  *) echo "usage: $0 [gcc|clang]" >&2; exit 1 ;;
esac

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"

exec docker run --rm \
  -v "$ROOT":/src:ro \
  -v darmok-ci-vcpkg:/vcpkg \
  -v darmok-ci-build-"$COMPILER":/build \
  -e CC="$CC" -e CXX="$CXX" -e VCPKG_ROOT=/vcpkg \
  ubuntu:latest sh -euxc '
    apt-get update
    apt-get install -y build-essential clang cmake ninja-build git curl zip unzip tar \
      autoconf autoconf-archive automake libtool pkg-config \
      libx11-dev libxrandr-dev libxkbcommon-dev libxinerama-dev libxcursor-dev libxi-dev \
      libgl1-mesa-dev libglu1-mesa-dev libwayland-dev wayland-protocols
    [ -d /vcpkg/.git ] || git clone --depth 1 https://github.com/microsoft/vcpkg /vcpkg
    [ -x /vcpkg/vcpkg ] || /vcpkg/bootstrap-vcpkg.sh -disableMetrics
    # the source is mounted read-only, build from a copy
    rm -rf /work && mkdir /work && cp -a /src/. /work && rm -rf /work/build
    cd /work
    cmake --preset release -DCMAKE_C_COMPILER=$CC -DCMAKE_CXX_COMPILER=$CXX -B /build
    cmake --build /build --config Release
    ctest --test-dir /build --build-config Release --output-on-failure
  '
