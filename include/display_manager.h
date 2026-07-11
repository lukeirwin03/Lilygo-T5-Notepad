#pragma once
#include <cstdint>
#include "epd_driver.h"

// Global framebuffer used by all drawing routines.
extern uint8_t *g_framebuffer;

namespace display_mgr {
  bool begin();
  void powerOn();
  void powerOff();
  void fullRefresh();
  void partialRefresh1bitFull(int passes = 1);                 // 1-bit full-screen live refresh (fast, no flash, no erasure); passes>1 builds darker black

  // --- Background refresh (runs on core 0) ---
  // Callers request a refresh; the background task performs it. These hide the
  // e-paper tradeoff: 1-bit is fast but can only ADD ink; a clear cycle flashes
  // but can ERASE ink.
  void requestLive();            // fast 1-bit full-screen redraw (drawing — add-only)
  void requestClearRedraw();     // full-screen clear cycle + redraw (Clear — erases everything)
  void startRefreshTask();       // launch the background refresh task on core 0 (call once in setup)

  void clearAndRedraw();                                       // full-screen clear cycle (flashes, erases ink) + redraw — for Clear/Undo
  uint8_t* framebuffer();
  constexpr int width()  { return EPD_WIDTH; }
  constexpr int height() { return EPD_HEIGHT; }
}
