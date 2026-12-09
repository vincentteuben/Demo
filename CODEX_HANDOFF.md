# Codex handoff — 2026-12-09

## Goal
Improve the TAB5 organic spectacle to at least 10 stable FPS; 20 FPS is a stretch goal. Preserve 1280x720, 3x3 anti-aliasing, animated SVG gradients and portable library boundaries. Prefer simple readable C++, reproducible benchmarks, and regression tests. No release tag changes. Do not equate FPS with correctness.

## Architecture
- Demo: src/spectacle.cpp parses the SVG, warps vector geometry, maintains gradient lookup tables, and adapts KEHMRA coverage to RGB565. src/tab5_spectacle.cpp owns the benchmark and application loop.
- RAITH: include/tab5_framebuffer.h owns native portrait 720x1280 staging, PPA clear, synchronous CPU memcpy to DSI scanout, optional blocking GDMA, and incremental dirty tiles for logical drawing.
- KEHMRA: coverage rasterizer in src/kehmra.cpp, default 6x6 sampling; fast target sets KEHMRA_AA_GRID=3.
- RASTA and PocketOS-Contracts: keep generic interfaces intact. All dependencies pinned.
- The second-core presentation experiment has been removed from RAITH and Demo. No worker, second staging buffer or parallel benchmark remains. The synchronous full-frame path is restored byte-for-byte from RAITH aab7c2e.

## Hardware evidence
ESP32-P4 TAB5, PlatformIO tab5_spectacle_fast, 1280x720, AA3, -O3. Last stable experiment (Demo c261077):
| Mode | FPS | Render ms | Present ms |
|---|---:|---:|---:|
| Uncached | 7.12 | 111.70 | 28.80 |
| Cached RGBA | 7.99 | 96.40 | 28.74 |
| Cached RGB565 | 8.59 | 87.80 | 28.68 |
| Synchronous presentation benchmark | 8.58 | 87.75 | 28.73 |

Stable live peak 8.88 FPS on that run; previous 8.90 FPS. Best live frame budget approximately 83 ms render + 29 ms present. Raster+shade approximately 70 ms (dominant); clear 5.4 ms, geometry 3.1 ms, palette 4.5 ms. Free PSRAM at last stable startup 20,460,540 bytes. The cleanup itself has not yet been built/flashed.

## Experiments not accepted
- Blocking AXI GDMA was slower than CPU memcpy (~41 vs 34 ms in early tests).
- Dual-core unpaced presentation 9.41 FPS benchmark, 9.65 peak, repeated DSI underruns.
- 16 KiB paced copies, 80/200 us pauses: 9.29/9.15 FPS, still repeated DSI underruns. Do not re-enable based solely on FPS.
- Internal SRAM preference for palettes and 1D caches gave little net speedup; retained.
- Earlier long run showed geometry timing increasing from ~3.2 to ~13.3 ms. Cause unverified; investigate with deterministic frames, CPU frequency, heap/cache statistics and timing decomposition. Do not assume cache eviction is established.
- The current presentation is not VSYNC page flipping; absence of logged underruns is not proof of no tearing.

## Suggested next steps
1. Build the fast target and rerun reference benchmark; verify visually and inspect serial log for underruns. Run existing native regression tests in dependency repos before modifying engines.
2. Profile KEHMRA scanline coverage and opaque span emission; optimize actual hot paths with identical reference images. Keep AA3 and gradient quantization.
3. Investigate partial presentation only if background behavior is explicitly addressed: pulsing background changes pixels across the screen. A static background is a different visual mode, not a like-for-like optimization. Track both old/new shape bounds if using dirty rectangles.
4. Consider true hardware page flipping only after verifying the DSI driver supports safe buffer ownership and VSYNC. Avoid resurrecting the failed concurrent memcpy experiment.
5. Keep one-flash deterministic benchmarks and compare end-to-end frame throughput, rendering time, presentation time, memory use, visual correctness and DSI errors. Use the same frame times; exclude warm-up. Do not claim hardware validation without actual measurements.

## Run
```sh
git pull
pio run -e tab5_spectacle_fast -t upload && pio device monitor -b 115200
```

## Follow-up — Codex minimum achieved
The reported patched build achieved 10.84 FPS in the controlled benchmark and 10.32–11.46 FPS over 214 live windows without logged DSI underruns; 600 host frames and 30 DSI readback frames matched. Physical tearing was not assessed. The coverage and native row optimizations are now integrated upstream, not patched locally. The cleanup must be revalidated; the earlier numbers refer to the patched build. 20 FPS remains open.

## Next iteration
KEHMRA now uses a sparse bitmap of potentially changed coverage blocks and an exact opaque-destination blend specialization. The standalone arithmetic benchmark is tests/blend_bench.cpp in KEHMRA. Re-run the 600-frame reference test and TAB5 verification before accepting performance. Page flipping remains blocked pending access to the actual M5GFX 0.3.1 panel handle, driver-owned multiple buffers and a verified scanout-completion ownership protocol. No unsafe raw pointer swapping or second-core copy was added.
