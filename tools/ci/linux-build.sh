#!/bin/sh
# Builds and tests the project like the Linux CI job (.github/workflows/test-build.yml):
# Ubuntu, the `release` preset, gcc or clang. Unlike CI it also compiles the samples. Needs a running docker daemon.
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

# the build dependencies live in a local image, docker caches its layers so this is instant after the first run
docker build -q -t darmok-ci-linux - <<'EOF' >/dev/null
FROM ubuntu:latest
RUN apt-get update && apt-get install -y build-essential clang cmake ninja-build git curl zip unzip tar \
      autoconf autoconf-archive automake libtool pkg-config \
      libx11-dev libxrandr-dev libxkbcommon-dev libxinerama-dev libxcursor-dev libxi-dev \
      libgl1-mesa-dev libglu1-mesa-dev libwayland-dev wayland-protocols \
    && rm -rf /var/lib/apt/lists/*
EOF

exec docker run --rm \
  -v "$ROOT":/src:ro \
  -v darmok-ci-vcpkg:/vcpkg \
  -v darmok-ci-build-"$COMPILER":/build \
  -e CC="$CC" -e CXX="$CXX" -e VCPKG_ROOT=/vcpkg \
  darmok-ci-linux sh -euxc '
    [ -d /vcpkg/.git ] || git clone --depth 1 https://github.com/microsoft/vcpkg /vcpkg
    [ -x /vcpkg/vcpkg ] || /vcpkg/bootstrap-vcpkg.sh -disableMetrics
    # the source is mounted read-only, build from a copy of the files a CI checkout would have
    # (tracked and untracked-but-not-ignored, so git-ignored local files do not hide CI failures)
    git config --global --add safe.directory /src
    rm -rf /work && mkdir /work
    (cd /src && git ls-files -co --exclude-standard -z | tar --format=posix --null -T - -cf -) | tar -xf - -C /work
    cd /work
    # the preset forces -m64, which is not a valid flag on aarch64 hosts
    [ "$(uname -m)" = x86_64 ] || NOM64="-DCMAKE_C_FLAGS= -DCMAKE_CXX_FLAGS="
    cmake --preset release -DCMAKE_C_COMPILER=$CC -DCMAKE_CXX_COMPILER=$CXX ${NOM64:-} -B /build
    # cap parallel jobs by memory (~4GB per compiler) so cc1plus is not OOM-killed
    JOBS=$(awk "/MemTotal/ {j=int(\$2/4000000); print (j<1?1:j)}" /proc/meminfo)
    cmake --build /build --config Release -j $JOBS
    ctest --test-dir /build --build-config Release --output-on-failure
  '
