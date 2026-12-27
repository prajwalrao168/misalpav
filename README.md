# MisalPav

**A GPU-composited, Linux-first file explorer written in C++20.**

MisalPav is built around a simple idea: browsing 100,000 files, skimming high-res photo folders, and scrubbing video clips should feel as immediate as scrolling at your monitor's refresh rate—with zero stalls, predictable memory usage, and no web runtime sitting between you and the filesystem.

---

## Why MisalPav

Traditional file explorers tend to break down on large or media-heavy directories for the same reasons:

- Synchronous directory reads and metadata calls freeze the UI thread.
- Retained widget trees choke when asked to lay out tens of thousands of entries.
- Eager CPU image decoding and unthrottled uploads blow through RAM/VRAM and drop frames.
- Hovering through video queues up redundant seeks that finish long after your cursor has moved on.

MisalPav tackles those directly by treating file browsing as a **real-time rendering and systems pipeline**, not a CRUD desktop form.

---

## The Vision

### Virtualized GPU Grid
Directories are rendered as instanced quads on the **SDL3 GPU API**, driven by compact GPU storage buffers and SPIR-V shaders. Only the visible viewport (plus a small overscan band) participates in layout and resource residency—keeping frame times smooth and memory `O(visible)` even across 100,000+ entries.

### Non-Blocking Filesystem Engine
Directory enumeration and metadata queries (`statx`) stream off the main thread in bounded batches so folders appear immediately and stay interactive while loading. Live changes arrive through `inotify` with event coalescing, and switching directories cancels in-flight scans immediately via cooperative cancellation (`std::stop_token`).

### Two-Stage Photo Pipeline & Capped VRAM
Thumbnails prioritize time-to-first-pixel over immediate perfection:
1. Extract embedded **EXIF thumbnails** first for near-instant visual feedback.
2. Decode full-resolution images only when needed and still on screen.

Decoded textures live in a **byte-capped VRAM LRU cache** fed through a per-frame GPU staging upload budget so fast scrolling never stalls the render loop or exhausts video memory.

### Two-Tier Video Hover Scrubbing
Moving the cursor across a video file triggers fast, responsive scrubbing without pile-ups:
- **Coarse pass:** jump straight to the nearest keyframe (`AVSEEK_FLAG_BACKWARD`) for instant feedback.
- **Fine pass:** refine to the exact frame after a short debounce window.
- **Stale-work drop:** generation IDs discard superseded seeks the moment the cursor moves.

FFmpeg (`libavformat`, `libavcodec`, `libavutil`, `libswscale`) stays optional behind `BUILD_FFMPEG`, falling back cleanly to a stub decoder when disabled.

### Fault Isolation & Honest Systems Hygiene
Corrupt images, unreadable permissions, broken symlinks, and malformed video streams fail gracefully inside their worker boundary—never crashing the UI. C library handles are managed with RAII, and performance claims are backed by repeatable benchmarks (cold/warm scan latency, time-to-first-thumbnail, p50/p95 scrub latency, peak RAM/VRAM).

---

## Architecture Overview

```text
  [ Background Workers ]                      [ Main Render Thread ]
  ┌──────────────────────────┐                ┌─────────────────────────┐
  │ Async Scanner + inotify  │── batches ───▶ │                         │
  │ (stop_token cancellable) │                │  Virtualized GPU Grid   │
  └──────────────────────────┘                │  (SDL3 GPU + SPIR-V)    │
  ┌──────────────────────────┐                │                         │
  │ Photo Loader             │── budgeted ──▶ │  VRAM LRU Texture Cache │
  │ (EXIF → full decode)     │   uploads      │  (byte-capped)          │
  └──────────────────────────┘                │                         │
  ┌──────────────────────────┐                │  Never blocks on I/O,   │
  │ Video Scrub Scheduler    │── gen-ID ────▶ │  decode, or seeking     │
  │ (coarse → fine, optional)│   frames       └─────────────────────────┘
  └──────────────────────────┘
```

---

## Roadmap

MisalPav is in active early development—the SDL3 GPU instanced grid renderer and build pipeline are up and running, and the remaining subsystems are being built incrementally:

1. **GPU Grid & Virtualization** — SDL3 GPU pipeline, instanced rendering, viewport windowing (`[first_row, last_row]` + overscan), and hit-testing for 100k+ entries.
2. **Async Filesystem Core** — Streaming `statx` scanner, bounded queues, cooperative cancellation, and `inotify` live updates.
3. **Photo Pipeline & VRAM Cache** — Embedded EXIF fast-path, `libjpeg-turbo` / `stb_image` decoding, per-frame upload budgets, and byte-capped LRU eviction.
4. **FFmpeg Hover Scrubbing** — Coarse-to-fine seeking, generation-ID cancellation, and stub fallback under `BUILD_FFMPEG=OFF`.
5. **Benchmarks & Hardware Acceleration** — Reproducible metrics harness plus exploring hardware decode (`NVDEC`/`VA-API`), GPU YUV-to-RGB shaders, or `io_uring` cold-cache scanning.

---

## Build & Run

### Prerequisites
- Linux
- C++20 compiler (GCC or Clang)
- CMake `>= 3.20`, Ninja (recommended), `pkg-config`
- `sdl3` (with GPU API support)
- `glslc` (for compiling GLSL shaders to SPIR-V)

### Configure, Build, and Launch

```bash
cmake -S . -B build/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
./build/debug/misalpav
```

Run from the repository root (compiled SPIR-V shaders are loaded from `build/debug/*.spv`). Use the mouse wheel to scroll and `Esc` to quit.

### Build Options

| Option | Default | Description |
| :--- | :--- | :--- |
| `ENABLE_SANITIZERS` | `OFF` | Build with AddressSanitizer and UndefinedBehaviorSanitizer. |
| `BUILD_FFMPEG` | `OFF` | Enable FFmpeg video decoding (stub fallback when `OFF`; backend not yet implemented). |

---

## Repository Layout

```text
.
├── CMakeLists.txt
├── shaders/
│   ├── card.vert        # Instanced quad vertex shader (compiled to SPIR-V)
│   └── card.frag        # Fragment shader
└── src/
    ├── main.cpp         # Window and event loop
    └── render/
        ├── gpu_grid.hpp # Grid state, instance & uniform types
        └── gpu_grid.cpp # SDL3 GPU device, pipeline, upload & render pass
```
