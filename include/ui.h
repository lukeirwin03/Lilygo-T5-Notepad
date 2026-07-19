#pragma once
#include <cstdint>

// The toolbar: the left column of square touch buttons (Clear, Undo, ...).
// Buttons are data-driven — add one with another addButton() in ui::init() and
// handle its id in main. Drawing/hit-testing are generic over the list.
namespace ui {
  // hitTest() returns one of these, or BTN_NONE.
  enum ButtonId { BTN_NONE = -1, BTN_CLEAR = 0, BTN_UNDO = 1, BTN_NEW = 2 };

  // Build the button list from the layout constants in config.h. Call once.
  void init();
  // Draw the toolbar: the vertical separator plus every button (outline + icon).
  void drawAll();
  // Return the id of the button at (x, y), or BTN_NONE.
  int hitTest(int16_t x, int16_t y);
}
