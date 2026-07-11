#include "brush.h"
#include "epd_driver.h"   // EPD_WIDTH, EPD_HEIGHT
#include <Arduino.h>

Brush::Brush(uint8_t color, int thickness)
  : color_(color), thickness_(thickness) {}

void Brush::setColor(uint8_t c) { color_ = c; }
void Brush::setThickness(int t) { thickness_ = t; }

// ---------------------------------------------------------------------------
// setPixel — the heart of the framebuffer format.
//
// The framebuffer packs two pixels per byte (4 bits each). To write one
// pixel without disturbing its neighbor, you have to:
//   1. Find which byte the pixel lives in.
//   2. Figure out whether it's the high nibble or low nibble of that byte.
//   3. Clear just that nibble (preserve the other).
//   4. OR in the new 4-bit gray value.
// ---------------------------------------------------------------------------
void Brush::setPixel(uint8_t* fb, int x, int y, uint8_t gray4) {
  // Bounds-check — silently drop pixels outside the panel. Lets stroke
  // endpoints overshoot the edge without crashing or wrapping around.
  if (x < 0 || x >= EPD_WIDTH || y < 0 || y >= EPD_HEIGHT) return;

  // Index of the byte that holds this pixel.
  // (y * EPD_WIDTH + x) is the linear pixel number; /2 collapses pairs.
  size_t idx = (size_t)(y * EPD_WIDTH + x) / 2;

  if (x & 1) {
    // Odd x → HIGH nibble (matches the driver's epd_draw_pixel convention).
    // Shift gray4 up by 4 bits; preserve the low nibble with mask 0x0F.
    fb[idx] = (uint8_t)((fb[idx] & 0x0F) | (gray4 << 4));
  } else {
    // Even x → LOW nibble.
    // No shift needed; preserve the high nibble with mask 0xF0.
    fb[idx] = (uint8_t)((fb[idx] & 0xF0) | (gray4 & 0x0F));
  }
}

// ---------------------------------------------------------------------------
// stamp — draw a filled circle at (cx, cy).
//
// The simplest correct approach: walk every pixel in the bounding square
// around (cx, cy) and keep the ones within the radius. Not the fastest
// possible algorithm, but obviously correct — which matters while learning.
// ---------------------------------------------------------------------------
void Brush::stamp(uint8_t* fb, int cx, int cy) const {
  int r = thickness_;
  int r2 = r * r;     // compare against r^2 instead of taking a sqrt
  for (int dy = -r; dy <= r; dy++) {
    for (int dx = -r; dx <= r; dx++) {
      if (dx * dx + dy * dy <= r2) {
        setPixel(fb, cx + dx, cy + dy, color_);
      }
    }
  }
}

// ---------------------------------------------------------------------------
// lineFromTo — Bresenham's line algorithm (the classic integer-only version).
//
// Why Bresenham? It walks from (x0, y0) to (x1, y1) one pixel at a time,
// choosing at each step whether to advance in x, y, or both, so the line
// stays straight and evenly spaced. No floats, no square roots — perfect
// for a microcontroller.
//
// We stamp a circle at each step instead of a single pixel, which gives
// a thick, gap-free stroke even on diagonal lines.
// ---------------------------------------------------------------------------
void Brush::lineFromTo(uint8_t* fb, int x0, int y0, int x1, int y1) const {
  int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);   // abs(x1 - x0)
  int dy = (y1 > y0) ? (y0 - y1) : (y1 - y0);   // -abs(y1 - y0) — note sign
  int sx = (x0 < x1) ? 1 : -1;                  // step direction in x
  int sy = (y0 < y1) ? 1 : -1;                  // step direction in y
  int err = dx + dy;                            // accumulated error

  while (true) {
    stamp(fb, x0, y0);                          // thick stroke = stamp each step
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }      // step in x
    if (e2 <= dx) { err += dx; y0 += sy; }      // step in y
  }
}
