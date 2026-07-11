# T5 Notepad

A handwriting-capture notepad for the **LilyGo T5 4.7"** capacitive-touch e-paper display (ESP32-S3). Write notes with a finger or capacitive stylus; each stroke is captured as vector data so it can be exported to a homelab for handwriting recognition and an AI agent that files notes as calendar events, tasks, etc.

## Hardware

- **Board:** LilyGo T5 4.7" e-paper v2.3 (ESP32-S3 variant)
- **Display:** 960 × 540, 4-bit grayscale (rendered as 1-bit black/white for fast, flash-free drawing)
- **Touch:** GT911 capacitive, 5-point, over I2C
- **Board file:** `boards/T5-ePaper-S3.json` (S3 + PSRAM layout)

## Build & flash

```bash
pio run -t upload && pio device monitor     # flash + serial monitor @ 115200
```

First build downloads the ESP32-S3 toolchain plus the `LilyGo-EPD47` and `SensorLib` libraries; subsequent builds are fast.

## What it does today

- **Draw** with a finger/stylus — fast, flash-free 1-bit ink that follows your finger.
- **Dotted writing grid** + a left **toolbar** with two square buttons: **Clear** (✕) and **Undo** (←).
- **Undo** removes the last stroke; **Clear** wipes the page (a full reset).
- **Stroke capture:** every stroke is recorded as a list of `{x, y}` points (the `strokes` module), kept in sync with what's on screen. This is the data that will be exported for recognition.

## How the rendering works (e-paper specifics)

The fast **1-bit** refresh can only *add* ink — it can't erase. So:

- **Drawing** uses 1-bit (fast, flash-free). A single pass comes out a little pale, but the repeated passes during a stroke build up to solid black.
- **Boot / Clear / Undo** render with multiple 1-bit passes (`SOLID_REFRESH_PASSES`) so the chrome comes up solid dark in one shot, and use a **clear cycle** (a brief screen flash) when they need to *erase* ink. The flash on erase is inherent to e-paper, not a bug.

A background refresh task on core 0 handles all screen updates; the main loop on core 1 handles touch + drawing + capture. Callers just request a refresh kind (`requestLive` / `requestClearRedraw`) and don't deal with the e-paper tradeoffs directly.

## Project layout

```
notepad/
├── platformio.ini              build config
├── boards/T5-ePaper-S3.json    custom S3 board definition
├── include/
│   ├── config.h                pins + all tunables (layout, grid, brush, refresh)
│   ├── brush.h                 Brush: stamp/line into the 4-bit framebuffer
│   ├── display_manager.h       framebuffer + background refresh (request API)
│   ├── touch_input.h           GT911 touch polling
│   ├── ui.h                    toolbar buttons (data-driven)
│   ├── undo_stack.h            PSRAM ring of framebuffer snapshots (visual undo)
│   └── strokes.h               captured stroke point-paths (the export data)
└── src/
    ├── main.cpp                setup + touch → draw/capture/undo/clear loop
    ├── brush.cpp               setPixel + Bresenham + filled-circle stamp
    ├── display_manager.cpp     framebuffer alloc + 1-bit / clear refresh task
    ├── touch_input.cpp         GT911 driver
    ├── ui.cpp                  toolbar draw + hit-test + icons
    ├── undo_stack.cpp          snapshot ring
    └── strokes.cpp             stroke point store
```

## Tuning (`include/config.h`)

- `TOOLBAR_WIDTH`, `BUTTON_SIZE`, `BUTTON_GAP` — toolbar layout.
- `GRID_SPACING` — dotted-grid density.
- `BRUSH_THICKNESS_DEFAULT` — stroke radius (pixels).
- `LIVE_REFRESH_TIME_US` — per-row drive while drawing (higher = darker / slower).
- `SOLID_REFRESH_PASSES` — passes used to render the chrome solid dark on boot/Clear/Undo.
- `UNDO_DEPTH` — number of framebuffer snapshots kept in PSRAM (~253 KB each).
- `SELFTEST_ON_BOOT` — diagnostic pattern (normally false).

## Roadmap

1. **Pages** — multiple note pages (stored in flash) with prev/next.
2. **MQTT export** — serialize the captured strokes to JSON and publish to the homelab.
3. **Homelab pipeline** (separate repo/service) — render strokes → handwriting recognition → AI agent → action (calendar event / task / …).

## C++ reference

If the C++ here is unfamiliar (`static`, namespaces, `uint8_t*`, classes, etc.), a cheat sheet lives at `../cpp-cheatsheet/`.
