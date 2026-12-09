# Demo

RAITH + RASTA + KEHMRA integration demo. A 1280x720 white canvas with the original bouncing KEHMRA logo.

Linux: install CMake, a C++ compiler, Git and SDL3 development libraries.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/demo
```

Escape or close the window to exit. Dependencies are pinned; the original SVG is loaded from the KEHMRA checkout. The logo is rasterized once in RGBA8888 and converted to RGB565 for RAITH. Desktop SDL3 is the initial target.

## Organic spectacle (desktop)

`sh build.sh` now opens the original KEHMRA color SVG in fullscreen at a logical 1280x720. Escape exits. A smooth vector field deforms all path anchors and cubic control points, including circles converted to cubic arcs. KEHMRA rasterizes each animated shape; Demo composites original linear/radial gradients with smoothly fading colors. The gradient adapter is intentionally local to this demo. The previous bouncing logo remains available as `./build/bounce`. The TAB5 target is unchanged.

## Organic spectacle (TAB5)

```sh
pio run -e tab5_spectacle -t upload && pio device monitor -b 115200
```

Uses the same animated shapes and gradients as desktop at 1280x720. The original color SVG is embedded; the two RGBA8888 surfaces, RGB565 output and RAITH staging buffer use PSRAM (about 10.55 MiB combined, excluding scanout and other allocations). Serial reports render, blit and present times. The original `tab5` target remains the bouncing benchmark. Full-frame compositing changes most pixels, so incremental presentation will not provide the same benefit as the bouncing demo.

### Fast TAB5 benchmark

`pio run -e tab5_spectacle_fast -t upload && pio device monitor -b 115200`

Uses -O3, 3x3 sampling and cached gradient palette indices. Axis-aligned gradients use one-dimensional caches; other gradients use a 16-bit index per pixel in PSRAM. Allocation failure falls back to computed positions. Startup compares 30 identical animation frames with cache off/on (two warm-up frames excluded), then runs the live animation. The reported benchmark FPS excludes input polling and serial reporting. Other build targets retain their existing settings.

The fast TAB5 target also compares synchronous and dual-core full-frame presentation over 30 identical frames, including final pipeline drain in elapsed time. The faster supported mode is selected for live animation. Parallel mode uses a second native staging buffer; each submitted buffer is owned by the presentation worker until completion. The live present timing measures submit/wait, not total copy time. This is not VSYNC page flipping.

Paced presentation experiment: 16 KiB chunks with 80 or 200 microsecond pauses. Live animation deliberately uses synchronous presentation until scanout health is validated; benchmark FPS alone is insufficient. Gradient color palettes and one-dimensional position caches prefer internal SRAM, with heap fallback. Full two-dimensional caches retain PSRAM and exact 1025-entry quantization.
