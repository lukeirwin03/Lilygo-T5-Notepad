#pragma once
#include <cstdint>

// Brush — owns the current drawing color and thickness, and knows how to
// stamp dots and draw lines into the 4-bit packed framebuffer used by
// display_manager.
//
// Framebuffer format (set by display_manager / the LilyGo-EPD47 driver):
//   Each byte stores TWO pixels.
//     High nibble (bits 7..4) = odd-x  pixel (x = 1, 3, 5, ...)
//     Low  nibble (bits 3..0) = even-x pixel (x = 0, 2, 4, ...)
//   (Matches the driver's epd_draw_pixel convention; see setPixel in brush.cpp.)
//   Each pixel value is 0..15 where 0 = black, 15 = white.
//
// This is the only file that knows about the packing. Everything else
// just calls stamp() / lineFromTo() and doesn't care how pixels are laid
// out in memory.
class Brush {
public:
  // Default: black ink (color=0), 3-pixel radius (thickness=3).
  Brush(uint8_t color = 0, int thickness = 3);

  // Stamp a single filled circle at (x, y) using the current color/thickness.
  void stamp(uint8_t* fb, int x, int y) const;

  // Draw a thick line from (x0, y0) to (x1, y1). Uses Bresenham's algorithm
  // and stamps a circle at every step along the way.
  void lineFromTo(uint8_t* fb, int x0, int y0, int x1, int y1) const;

  // Tunables — these will be wired up to the button bar later.
  uint8_t color() const     { return color_; }
  int     thickness() const { return thickness_; }
  void setColor(uint8_t c);
  void setThickness(int t);

private:
  // Set a single pixel in the framebuffer. Static because it doesn't depend
  // on any instance state — it's just a memory-format helper.
  static void setPixel(uint8_t* fb, int x, int y, uint8_t gray4);

  uint8_t color_;       // 0..15 (0 = black, 15 = white)
  int     thickness_;   // radius in pixels of the round stamp
};
