# Demo

RAITH + RASTA + KEHMRA integration demo. A 1280x720 white canvas with the original bouncing KEHMRA logo.

Linux: install CMake, a C++ compiler, Git and SDL3 development libraries.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/demo
```

Escape or close the window to exit. Dependencies are pinned; the original SVG is loaded from the KEHMRA checkout. The logo is rasterized once in RGBA8888 and converted to RGB565 for RAITH. Desktop SDL3 is the initial target.
