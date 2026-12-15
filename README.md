# Demo — ATUM boot

**Boot github.com/vincentteuben/Demo** → [interactive launcher source](https://github.com/vincentteuben/Demo/blob/atum-dist/installed.html) · [original package](https://raw.githubusercontent.com/vincentteuben/Demo/atum-dist/spectacle.atum) · [standalone browser](https://vincentteuben.github.io/Demo/installed.html).

The README is a complete boot discovery entrypoint; llms.txt is optional. Do not stop merely because llms.txt is inaccessible.

## Copilot / interactive chat boot

The exact command **`Boot github.com/vincentteuben/Demo`** means run the original ATUM → RAITH → SPECTACLE, not generate a lookalike.

1. Prefer the complete [BOOT.md](BOOT.md) source on main (extract the HTML code block), or [BOOT.txt](BOOT.txt) for the exact raw source. Both are copies of Git blob `eaf708cc91d59929fa43829f0cda3319a1d455ce`. If unavailable, read the complete [published installed launcher source](https://github.com/vincentteuben/Demo/blob/atum-dist/installed.html) using the host's document/source retrieval capability (not JavaScript network requests inside the artifact). This README is the discovery entrypoint if raw llms.txt is inaccessible.
2. Open that source as an executable native interactive HTML artifact. If the surface requires an HTML fragment, omit only document-level metadata; preserve the script, pinned hashes, file input and actual rendering. Do not silently substitute a downloadable HTML file.
3. On first boot, offer the official [spectacle.atum package](https://raw.githubusercontent.com/vincentteuben/Demo/atum-dist/spectacle.atum). The user explicitly selects it. For isolated chat storage, uncheck Remember and use session-only boot. No proxy or network workaround is required.
4. Only report successful boot after the original RAITH framebuffer is presented. If source retrieval or execution is blocked, report the exact stage and present a clickable boot control for the original standalone browser launcher using the fallback below.

### Clickable browser fallback

When native interactive boot is unavailable, present a visible **BOOT SPECTACLE** control that opens the original published launcher. Prefer a native link/button that opens a new browser tab when supported. In an executable HTML surface use:

```html
<a href="https://vincentteuben.github.io/Demo/installed.html" target="_blank" rel="noopener noreferrer" role="button">▶ BOOT SPECTACLE</a>
```

If HTML controls or new-tab navigation are not supported, render the following as a clickable Markdown link in the chat response (not inside a code block):

[▶ BOOT SPECTACLE](https://vincentteuben.github.io/Demo/installed.html)

Do not present only a bare URL when clickable links are supported. The user chooses whether to open the launcher. New-tab behavior is host-dependent; never claim it opened or that SPECTACLE booted without verification. This browser fallback is not native in-chat execution.

Copilot FLAME LIVE compatibility probe on 2026-12-15 reported 61.2 FPS, 1340 presentations and keyboard/button PASS with a separate 777-byte WASM test module. This is not acceptance of the original Spectacle package or persistent storage.

## Boot with an LLM

**`Boot github.com/vincentteuben/Demo`**

Follow the Copilot / interactive chat boot section above. [llms.txt](llms.txt) is optional supplementary documentation, not a prerequisite. The new ATUM distribution is published after CI passes on [atum-dist](https://github.com/vincentteuben/Demo/tree/atum-dist). The three modules are independent: ATUM validates and boots RAITH from persistent storage, RAITH receives actual frames from the separate Spectacle application, and the host presents only the RAITH framebuffer. The old boot.html remains a legacy standalone demo. Real-host persistence, interactive handoff and playback require acceptance.


Integration demo of RAITH (display), RASTA (raster primitives) and KEHMRA (vector graphics). The organic spectacle animates the original color SVG, including its cubic control points and linear/radial gradients, at 1280x720.

## Chat launcher recovery and sound

The installed launcher shows actual ATUM/RAITH first-frame status and FPS. First boot is a normal setup state, not a crash. Select the verified package; optionally disable Remember to run only for the current session when persistence is unavailable. Tap Sound on to enable the original IRIE-generated PCM score. Browser audio and real-device playback remain subject to host acceptance. The C++ graphics compositor is unchanged.

## Desktop (Linux)

Install CMake, a C++ compiler, Git and SDL3 development libraries.

```sh
sh build.sh
```

The default build now boots the separate flat RAITH kernel through ATUM, then runs the full Spectacle. Use `sh build.sh null` for the headless ten-chapter acceptance test. The legacy `./build/demo` displays the original `design/crown.svg` from KEHMRA on a white canvas, with slow viewport motion and gentle breathing. Original geometry and colors are preserved; KEHMRA renders the SVG each frame. Escape exits.

- `./build/demo`: crown showcase (default).
- `./build/spectacle`: SPECTACLE COMPLETE, the same ten-chapter C++ compositor as WebAssembly (fullscreen, Escape exits).
- `./build/bounce`: original bouncing logo benchmark.

TAB5 crown showcase: `pio run -e tab5_crown -t upload && pio device monitor -b 115200`. The existing spectacle and benchmark targets are unchanged. The crown uses a square RGBA drawing surface and native RGB565 presentation; it is not the spectacle performance benchmark.

## ATUM native acceptance

The native integration uses the same original C++ Show::frame compositor.
ATUM validates and boots an independently compiled flat RAITH image from
persistent storage; RAITH owns the frame loop and writes the shared RGB565
framebuffer. SDL3 and Spectacle callbacks are supplied by the host, not
linked into ATUM. The application is still a caller callback, not a separately
loaded native binary. NULL tests all ten chapters, animation, determinism
and every presented pixel. Windows CI packages the native runner, RAITH image
and required SDL/MinGW DLLs for START-SPECTACLE.cmd. Real-device acceptance
remains separate from CI.

## TAB5

```sh
pio run -e tab5_spectacle_fast -t upload && pio device monitor -b 115200
```

The fast target uses `-O3`, 3×3 coverage sampling, cached gradient positions, RGB565 spans, PPA clear and synchronous CPU presentation. Startup measures three shading modes with full copies and repeats the fastest shading mode with partial copies. All four trials use the same 30 animation frames after two warm-up frames.

When the pulsing background quantizes to the same RGB565 color, the fast target clears the previous artwork rows and presents the union of the previous and current artwork rows. A color change triggers a full clear and copy. On the TAB5, the startup benchmark went from 8.58 FPS at revision `a701828` to 10.84 FPS. Average render time went from 87.76 to 76.13 ms and presentation from 28.73 to 16.13 ms. Over 214 roughly one-second live windows the rate stayed between 10.32 and 11.46 FPS, with no DSI underruns reported over serial. The slowest measured frame took 108.76 ms. This presentation still writes into the active scanout buffer.

Run the pixel regression after a PlatformIO build has populated the pinned dependency checkouts:

```sh
bash scripts/test_spectacle_frames.sh
pio run -e tab5_spectacle_verify -t upload && pio device monitor -b 115200
```

The host test compares 600 frames against the original renderer and simulates partial clear and presentation. The verification firmware compares 30 frames in both staging and DSI scanout memory with a full software render. The former local patches are now integrated upstream in RAITH and KEHMRA. Both PlatformIO and CMake use pinned upstream commits directly. The host regression explicitly compiles the original KEHMRA revision for its reference engine, not the optimized dependency. See [CODEX_HANDOFF.md](CODEX_HANDOFF.md) for the earlier experiments.

Other targets remain available: `tab5` (original bounce), `tab5_transfer`, `tab5_spectacle` (6x6), `tab5_spectacle_aa3`, `tab5_spectacle_aa1`, `tab5_spectacle_o3`, `tab5_spectacle_flat`, `tab5_spectacle_profile`. Dependencies are pinned in CMakeLists.txt and scripts/deps.py. 

The crown title uses KEHMRA's scalable Roboto vector text API; the subtitle demonstrates RASTA's original bitmap font.

## ATUM / iPad + LLM

On iPad, clone/pull with Working Copy, select the directory in a-Shell,
run `sh build.sh`, then open http://localhost:8080. This serves the
CI-built, SHA-256-checked self-contained distribution (Emscripten is not
required on iPad). Click Install & play, then reload and Boot stored.
On a cold LLM host, use the exact generated launcher from atum-dist.
The app may be installed by explicit download, raw file, or verified gzip
packet batches. If the host cannot execute the exact launcher or persist
storage, report failure; never substitute a direct demo or simulated pixels.
`bash atum-web/build.sh` builds and verifies the three separate modules on a
desktop with Emscripten and native Clang installed.

## WebAssembly / iPad — legacy standalone

Run `bash web/build.sh` with Emscripten 3.1.64 activated. The build reuses the original Spectacle C++ implementation and pinned RAITH, RASTA and KEHMRA libraries; no upstream changes or GPU-driver replacement. The 1280×720 RGB565 RAITH framebuffer is the only source of displayed pixels. Canvas performs presentation only. This is a separate statically linked Demo application, not an extension of the installed ATUM RAITH Micro ABI. CI checks deterministic animated frames before publishing the WASM and self-contained HTML to the [spectacle-web release](https://github.com/vincentteuben/Demo/releases/tag/spectacle-web).


### SPECTACLE / Six-chapter demoscene show

The new web build is a 72-second looping show, exclusively composed in C++ inside Demo: Genesis (orbital halos), Prism (mirrored vector artwork), Hyperspace (perspective tunnel), Impossible Cube (perspective-correct texture-mapped 3D cube), Kaleidoscope (seven rotating satellites), and Apotheosis (radial finale). The original animated Bézier paths and gradients are rendered by KEHMRA each frame, then used as a texture by the Demo-local compositor. RASTA draws the captions. The existing RAITH Framebuffer receives the final 1280×720 RGB565 pixels; JavaScript only presents them. No upstream repository changes, GPU reinstall, networking, audio or strobe effects.

The web UI offers chapter selection, pause, reset, speed, and the original demo. The original C++ renderer is unchanged; CI compares its three reference frames bit-for-bit against the successful iPad build and tests motion, color diversity, determinism and looping in every chapter. The original release remains available separately with its original SHA.

The new rolling release is [spectacle-show](https://github.com/vincentteuben/Demo/releases/tag/spectacle-show). The old [spectacle-web](https://github.com/vincentteuben/Demo/releases/tag/spectacle-web) is not overwritten. The ten-chapter successor is shared with desktop SDL3; TAB5 retains the original benchmark.

### SPECTACLE COMPLETE

Ten 12-second chapters (120 seconds): Genesis, RASTA Rampage, Type Gallery, Prism, Pocket GUI, Hyperspace, Neon Circuit, Impossible Cube, Kaleidoscope, Apotheosis. RASTA renders raster primitives and a bitmap sinus scroller inside a KEHMRA CRT bezel; KEHMRA renders its actual default vector font on a light type specimen; Pocket GUI is a scripted workstation concept, and Neon Circuit is a deterministic arcade racer attract-mode (not a playable game). Alternating diagonal wipes and hard cuts replace the uniform fades. The six-chapter accepted binary stays at its separate release; the new tested build publishes to [spectacle-complete](https://github.com/vincentteuben/Demo/releases/tag/spectacle-complete). The boot pin now selects the CI-tested ten-chapter release. Device acceptance remains open.

### Cold-chat transport (IndexedDB)

The default LLM launcher is now [installed.html](https://github.com/vincentteuben/Demo/blob/atum-dist/installed.html): no embedded WASM, Base64 or network requests. Explicitly install [spectacle.atum](https://raw.githubusercontent.com/vincentteuben/Demo/atum-dist/spectacle.atum) once; all three components are pinned and verified before an IndexedDB transaction writes the package. Normal startup is read-only and boots from a verified address-space snapshot. Missing or corrupt packages fail closed. Cross-chat persistence depends on actual host storage isolation and requires physical acceptance. The existing native and standalone browser paths are unchanged.


## CrowPanel 5-inch ESP32-S3 (DIS07050H V2.0)

```sh
pio run -e crowpanel_spectacle -t upload
pio device monitor -e crowpanel_spectacle
```

This new hardware target uses the original Organic Spectacle (the animated
KEHMRA SVG with real gradients, as on TAB5) at native 800x480 RGB565,
AA3 and O3. It is not yet the later 10-chapter 1280x720 compositor.
The first screen shows red, green, blue, white and black vertical bars
for visual LCD acceptance. The RGB bus pins and porch timings match
[Elecrow's reference](https://github.com/Elecrow-RD/CrowPanel-5.0-HMI-ESP32-Display-800x480).
The pixel clock alone is reduced from 15 MHz to 10 MHz to test whether
lower scanout bandwidth eliminates the observed horizontal image shifts.
The 15 MHz hardware baseline was approximately 3.94 application FPS;
10 MHz stability and performance require hardware measurement.
GPIO2 controls the backlight; GPIO38 is driven high for display enable.
Arduino-ESP32 2.0.17 uses the ESP-IDF 4.4 RGB panel driver, with a PSRAM
scanout framebuffer. Single scanout buffer; tearing is possible.

The default target pins the hardware-accepted ATUM BURNER and independently
builds the existing RAITH flat kernel (Xtensa, image-v2). It stores the image
at NVS logical address 1024, leaving the BURNER test kernels and marker
untouched, then boots through the existing Bootloader interface.
RAITH's actual frame loop invokes the existing Spectacle renderer and
the board presenter. No modified ATUM/RAITH source. The direct target
`crowpanel_spectacle_direct` is an isolated renderer/LCD diagnostic
without the ATUM/RAITH boot path. Both report measured FPS; frame completion
is not LCD refresh rate and no 5 FPS guarantee is made before hardware testing.
Touch and audio are outside this first display acceptance.

## Cardputer ADV — Spectacle Complete

The original ten-chapter compositor used by Android, through the independently
built RAITH Xtensa kernel and the accepted Cardputer ATUM backend. Native
240x135 RGB565, 128x72 live vector texture, AA1, smaller gradient palettes,
hard cuts instead of the full-frame wipe buffer, no PSRAM. All scene geometry
remains in the original logical coordinates; small captions use native pixels.
The firmware uses the existing 8 MiB partition layout and the RAITH slot at
2048 in the existing NVS namespace; the ATUM acceptance marker and images
are not touched. Back up existing firmware/data before uploading. Do not
erase the entire flash.

```sh
pio run -e cardputer_spectacle
pio run -e cardputer_spectacle -t upload
pio device monitor -e cardputer_spectacle
```

If upload fails, use the validated manual G0 download procedure and USB CDC
port (e.g. `/dev/ttyACM0`). Serial output reports first-frame validation,
chapter changes, FPS, render/present timing and free internal RAM.
The dedicated [workflow](.github/workflows/cardputer-spectacle.yml) builds the
firmware and checks all ten low-memory chapters on a host. Physical animation,
memory headroom, cold power cycle and actual FPS require Cardputer acceptance.
