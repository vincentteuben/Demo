#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

deps="$PWD/.pio/demo-deps"
scratch=$(mktemp -d)
trap 'rm -r -- "$scratch"' EXIT
mkdir "$scratch/reference"
git archive a701828 src/spectacle.cpp src/spectacle.h | tar -x -C "$scratch/reference"
git -C "$deps/kehmra" show d07d822e785edba4ca03d63be201cbe07eafd5ce:src/kehmra.cpp > "$scratch/reference-engine.cpp"

# Compile the same workload with the original Demo and the pinned KEHMRA.
flags=(-std=c++17 -O3 -ffp-contract=off -DDisplay=RastaDisplay -DKEHMRA_AA_GRID=3
       -DSPECTACLE_POSITION_CACHE '-DCOLOR_LOGO_PATH=".pio/demo-deps/kehmra/design/khemra_color.svg"'
       -I"$deps/kehmra/include" -I"$deps/rasta/include" -I"$deps/tinyxml2")
reference=(-DSpectacle=ReferenceSpectacle -DKehmra=ReferenceKehmra -DKehmraContext=ReferenceKehmraContext)
compiler=${CXX:-c++}
"$compiler" "${flags[@]}" "${reference[@]}" -c "$scratch/reference/src/spectacle.cpp" -o "$scratch/reference-show.o"
"$compiler" "${flags[@]}" "${reference[@]}" -c "$scratch/reference-engine.cpp" -o "$scratch/reference-engine.o"
"$compiler" "${flags[@]}" -Isrc -I"$scratch" tests/spectacle_frames.cpp src/spectacle.cpp \
    "$deps/kehmra/src/kehmra.cpp" "$deps/rasta/src/rasta.cpp" "$deps/tinyxml2/tinyxml2.cpp" \
    "$scratch/reference-show.o" "$scratch/reference-engine.o" -o "$scratch/spectacle-frames"
"$scratch/spectacle-frames"
