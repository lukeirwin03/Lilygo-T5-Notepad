#pragma once
#include <cstdint>

// Captures handwriting as vector strokes (sequences of points) so the notes can
// later be exported to a homelab for handwriting recognition. Strokes are kept
// in sync with what's drawn: each drawing stroke is recorded, Undo removes the
// last stroke, and Clear removes all. Internally, stroke `i` is the contiguous
// range pool[start[i] .. start[i]+len[i]] of Point{int16_t x, y}.
namespace strokes {
  struct Point { int16_t x; int16_t y; };

  bool begin();                          // allocate the point pool (PSRAM). Call once at startup.
  void beginStroke();                    // start a new stroke (finger-down).
  void addPoint(int16_t x, int16_t y);   // append a point to the in-progress stroke.
  void endStroke();                      // finalize the in-progress stroke (finger-up).
  bool undo();                           // remove the last stroke; returns false if there are none.
  void clear();                          // remove all strokes.
  int  count();                          // number of finalized strokes.
}
