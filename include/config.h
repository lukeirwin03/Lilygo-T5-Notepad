#pragma once
#include <cstdint>

namespace config {
  // -- Hardware pins (LilyGo T5 4.7" S3) --
  // Same values as calendar-dashboard. These match the official
  // LilyGo-EPD47 utilities.h for the ESP32-S3 variant.
  constexpr int TOUCH_SDA     = 18;
  constexpr int TOUCH_SCL     = 17;
  // LilyGo-EPD47's utilities.h defines TOUCH_INT as a macro, so we use
  // TOUCH_INT_PIN here to avoid the naming collision.
  constexpr int TOUCH_INT_PIN = 47;

  // -- Brush defaults --
  // The framebuffer is 4-bit grayscale: 0 = black, 15 = white.
  constexpr uint8_t BRUSH_COLOR_DEFAULT     = 0;   // black ink
  constexpr int     BRUSH_THICKNESS_DEFAULT = 3;   // pixel radius of the round stamp

  // -- Notepad UI layout --
  // The screen is 960x540. The left TOOLBAR_WIDTH columns hold the Clear and
  // Undo buttons (two squares stacked vertically); everything to the right is
  // the dotted writing area (full height).
  constexpr int TOOLBAR_WIDTH = 144;     // width of the left button column
  constexpr int BUTTON_SIZE   = 96;     // edge length of each square button
  constexpr int BUTTON_GAP    = 24;     // vertical gap above and between buttons
  // Dotted-grid spacing for the writing area, in pixels.
  constexpr int GRID_SPACING = 32;
  // How many framebuffer snapshots the undo buffer keeps. Each is ~253 KB in
  // PSRAM, so 8 = ~2 MB of the 8 MB PSRAM.
  constexpr int UNDO_DEPTH = 8;

  // -- Live refresh tuning --
  // Per-row output time in microseconds for the 1-bit fast refresh path.
  // Higher = darker strokes but slower. Lower = faster but lighter.
  //   30 → ~16ms per refresh (very fast, slightly lighter black)
  //   50 → ~27ms (good default)
  //   100 → ~54ms (heavy black, more lag)
  // Total refresh is roughly: time_us × 540 rows.
  constexpr int32_t LIVE_REFRESH_TIME_US = 50;

  // Number of 1-bit passes used to render the chrome solid dark in one shot
  // (boot, Clear, Undo). A single pass comes out pale; several build up to solid
  // black. Live drawing stays at 1 pass (it darkens naturally over a stroke).
  constexpr int SOLID_REFRESH_PASSES = 8;

  // -- Diagnostics --
  // On boot, draw a known asymmetric test pattern and refresh it once via the
  // grayscale path (known-good) and once via the 1-bit path, with pauses and
  // serial logs, so the two renderings can be compared visually. Any visible
  // difference between them is a 1-bit mapping bug. Set false for normal use.
  constexpr bool SELFTEST_ON_BOOT = false;
}
