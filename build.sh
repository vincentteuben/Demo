#!/bin/sh
set -eu
cd "$(dirname "$0")"
case "${1:-$(uname -s)}" in
    ipad|Darwin|iOS|iPadOS) exec python3 atum-web/run_ipad.py ;;
esac
if [ "${1:-}" = null ]; then
    cmake -S . -B build-null -DDEMO_HEADLESS=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build build-null --target spectacle_atum_null -j
    exec ./build-null/spectacle_atum_null build-null/raith.img build-null/bootloader.nv
fi
cmake -S . -B build -DDEMO_HEADLESS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build --target spectacle_atum -j
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) exec ./build/spectacle_atum.exe build/raith.img build/bootloader.nv ;;
    *) exec ./build/spectacle_atum build/raith.img build/bootloader.nv ;;
esac
