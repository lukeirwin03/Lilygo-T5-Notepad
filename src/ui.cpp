#include "ui.h"
#include "config.h"           // TOOLBAR_WIDTH, BUTTON_SIZE, BUTTON_GAP
#include "display_manager.h"  // framebuffer(), height()
#include "epd_driver.h"       // epd_draw_rect, epd_draw_vline, epd_write_line
#include <Arduino.h>

namespace {
  // A square touch button in the toolbar.
  struct Button {
    int id;
    int x, y;    // top-left
    int w, h;    // size
  };

  // Room to grow (Pen/Circle/Rect tools later). Two used today.
  Button buttons[8];
  int    buttonCount = 0;

  void addButton(int id, int y) {
    int x = (config::TOOLBAR_WIDTH - config::BUTTON_SIZE) / 2;
    buttons[buttonCount++] = { id, x, y, config::BUTTON_SIZE, config::BUTTON_SIZE };
  }

  // ~3px-thick black line: stack three 1px lines so icons read clearly on e-paper.
  void thickLine(uint8_t* fb, int x0, int y0, int x1, int y1) {
    epd_write_line(x0,     y0,     x1,     y1,     0, fb);
    epd_write_line(x0 + 1, y0,     x1 + 1, y1,     0, fb);
    epd_write_line(x0,     y0 + 1, x1,     y1 + 1, 0, fb);
  }

  // "Clear": an X inside the button.
  void drawClearIcon(uint8_t* fb, int bx, int by, int s) {
    int m = s / 4;   // inset margin
    thickLine(fb, bx + m,     by + m,     bx + s - m, by + s - m);
    thickLine(fb, bx + s - m, by + m,     bx + m,     by + s - m);
  }

  // "Undo": a left-pointing (back) arrow.
  void drawUndoIcon(uint8_t* fb, int bx, int by, int s) {
    int midY  = by + s / 2;
    int left  = bx + s / 4;
    int right = bx + 3 * s / 4;
    int head  = s / 4;
    thickLine(fb, right, midY, left, midY);                // shaft
    thickLine(fb, left,  midY, left + head, midY - head);  // upper barb
    thickLine(fb, left,  midY, left + head, midY + head);  // lower barb
  }

  // "New": a plus sign.
  void drawNewIcon(uint8_t* fb, int bx, int by, int s) {
    int midX = bx + s / 2, midY = by + s / 2;
    int arm = s / 4;
    thickLine(fb, midX - arm, midY, midX + arm, midY);
    thickLine(fb, midX, midY - arm, midX, midY + arm);
  }

  void drawIcon(uint8_t* fb, int id, int bx, int by, int s) {
    if (id == ui::BTN_CLEAR)      drawClearIcon(fb, bx, by, s);
    else if (id == ui::BTN_UNDO)  drawUndoIcon(fb, bx, by, s);
    else if (id == ui::BTN_NEW)   drawNewIcon(fb, bx, by, s);
  }
}

namespace ui {

void init() {
  buttonCount = 0;
  addButton(BTN_CLEAR, config::BUTTON_GAP);
  addButton(BTN_UNDO,  config::BUTTON_GAP + config::BUTTON_SIZE + config::BUTTON_GAP);
  addButton(BTN_NEW,   config::BUTTON_GAP + 2 * (config::BUTTON_SIZE + config::BUTTON_GAP));
}

void drawAll() {
  uint8_t* fb = display_mgr::framebuffer();
  int H = display_mgr::height();
  // Separator between the toolbar and the writing area.
  epd_draw_vline(config::TOOLBAR_WIDTH, 0, H, 0, fb);
  for (int i = 0; i < buttonCount; i++) {
    const Button& b = buttons[i];
    epd_draw_rect(b.x, b.y, b.w, b.h, 0, fb);   // outline
    drawIcon(fb, b.id, b.x, b.y, b.w);          // icon (instead of a text label)
  }
}

int hitTest(int16_t x, int16_t y) {
  for (int i = 0; i < buttonCount; i++) {
    const Button& b = buttons[i];
    if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return b.id;
  }
  return BTN_NONE;
}

}  // namespace ui
