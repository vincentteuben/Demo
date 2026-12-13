#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
command -v em++ >/dev/null
out="$PWD/build-atum-web"
deps="$out/deps"
mkdir -p "$deps"
dep(){
  local name=$1 repo=$2 rev=$3
  if [[ ! -d "$deps/$name/.git" ]]; then
    git clone --no-checkout "https://github.com/$repo.git" "$deps/$name"
  fi
  git -C "$deps/$name" checkout --detach "$rev"
}
dep atum vincentteuben/atum d2ada88328e58b2dc6575d9a066e4eb950cc0cc9
dep raith vincentteuben/raith 9897424ded107034befc08753e9419e2845d12ac
dep contracts vincentteuben/PocketOS-Contracts b84042492a00d497d0939b10d534b3abf23e6bcb
dep rasta vincentteuben/rasta c614e76c3ce530ec45152298b553bc685d46770a
dep kehmra vincentteuben/kehmra 1930c98814d23299bdccf5d8e73a69babee9b294
dep irie vincentteuben/irie f8cd1f5c893c33da6633ca8cea05a0be22335944
dep tinyxml2 leethomason/tinyxml2 10.0.0
flags="-std=c++17 -O3 -ffp-contract=off -fno-exceptions"
graphics="-DDisplay=RastaDisplay -DDEMO_WEB -DKEHMRA_AA_GRID=3 -DSPECTACLE_POSITION_CACHE -Isrc -Iweb -I$deps/rasta/include -I$deps/kehmra/include -I$deps/tinyxml2"
em++ $flags -I"$deps/irie/include" -c "$deps/irie/src/irie.cpp" -o "$out/irie.o"
em++ $flags -Isrc -Iweb -I"$deps/irie/include" -c atum-web/application.cpp -o "$out/main.o"
em++ $flags $graphics -c web/show.cpp -o "$out/show.o"
em++ $flags $graphics -c src/spectacle.cpp -o "$out/spectacle.o"
em++ $flags $graphics -c "$deps/kehmra/src/kehmra.cpp" -o "$out/kehmra.o"
em++ $flags $graphics -c "$deps/rasta/src/rasta.cpp" -o "$out/rasta.o"
em++ $flags -c "$deps/tinyxml2/tinyxml2.cpp" -o "$out/xml.o"
em++ $flags "$out/main.o" "$out/show.o" "$out/spectacle.o" "$out/kehmra.o" "$out/rasta.o" "$out/xml.o" "$out/irie.o" \
 --no-entry -sSTANDALONE_WASM=1 -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=1048576 -sALLOW_MEMORY_GROWTH=0 \
 -sEXPORTED_FUNCTIONS='["_demo_width","_demo_height","_demo_pixels","_demo_init","_demo_frame","_demo_original_frame","_demo_duration","_demo_chapter","_demo_audio_rate","_demo_audio_count","_demo_audio_beat"]' \
 -o "$out/application.wasm"
sh "$deps/atum/tools/build_wasm_burner.sh" "$out/atum"
sh "$deps/raith/kernel/build_web.sh" "$out/raith" "$deps/contracts"
python3 atum-web/bundle.py "$out"
node atum-web/test.mjs "$out"
