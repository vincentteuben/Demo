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
