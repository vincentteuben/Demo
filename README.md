# Demo

Integration demo of RAITH (display), RASTA (raster primitives) and KEHMRA (vector graphics). The organic spectacle animates the original color SVG, including its cubic control points and linear/radial gradients, at 1280x720.

## Desktop (Linux)

Install CMake, a C++ compiler, Git and SDL3 development libraries.

```sh
sh build.sh
```

Escape exits. The original bouncing logo is available as `./build/bounce`.

## TAB5

```sh
pio run -e tab5_spectacle_fast -t upload && pio device monitor -b 115200
```

The fast target uses -O3, 3x3 coverage sampling, cached gradient positions, RGB565 span palettes, PPA clear and synchronous CPU presentation. It renders directly in the native portrait staging buffer. Startup compares three shading modes over the same 30 animation frames (two warm-up frames excluded), then starts the live animation. The renderer retains full resolution, animated gradients and the pulsing background. Color palettes and one-dimensional caches prefer internal SRAM; full two-dimensional caches use PSRAM. See [CODEX_HANDOFF.md](CODEX_HANDOFF.md) for measurements and next steps.

Other targets remain available: `tab5` (original bounce), `tab5_transfer`, `tab5_spectacle` (6x6), `tab5_spectacle_aa3`, `tab5_spectacle_aa1`, `tab5_spectacle_o3`, `tab5_spectacle_flat`, `tab5_spectacle_profile`. Dependencies are pinned in CMakeLists.txt and scripts/deps.py. 
