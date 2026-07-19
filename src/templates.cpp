#include "templates.h"
#include "config.h"
#include "display_manager.h"
#include "epd_driver.h"    // epd_draw_rect, epd_draw_hline, writeln, GFXfont
#include "firasans.h"      // FiraSans
#include <Arduino.h>
#include <stdio.h>         // snprintf

namespace {

// Draw a text label at the left margin, then a writing line that runs from just
// after the label to the right margin. If `label` is null, just draw a full-width line.
void labeledLine(uint8_t* fb, int left, int right, int y, const char* label) {
  int32_t cx = left, cy = y;
  int lineX = left;
  if (label) {
    writeln((const GFXfont*)&FiraSans, label, &cx, &cy, fb);
    lineX = cx + 12;
  }
  if (lineX < right) {
    // 3px-thick line so it's easy to write on.
    epd_draw_hline(lineX, y - 1, right - lineX, 0, fb);
    epd_draw_hline(lineX, y,     right - lineX, 0, fb);
    epd_draw_hline(lineX, y + 1, right - lineX, 0, fb);
  }
}

}  // namespace

namespace templates {

void drawForm(Type t) {
  uint8_t* fb = display_mgr::framebuffer();
  int left  = config::TOOLBAR_WIDTH + 30;   // just right of the toolbar
  int right = display_mgr::width() - 30;    // right margin

  switch (t) {
    case NOTE:
      // Blank — grid only.
      break;

    case TASK:
      // A checkbox + a line to write the task on.
      epd_draw_rect(left, 60, 40, 40, 0, fb);
      epd_draw_hline(left + 54, 80, right - (left + 54), 0, fb);
      break;

    case EVENT:
      labeledLine(fb, left, right, 110, "Title:");
      labeledLine(fb, left, right, 250, "Date:");
      labeledLine(fb, left, right, 360, "Time:");
      break;

    case LIST: {
      char num[4];
      for (int i = 0; i < 6; i++) {
        snprintf(num, sizeof(num), "%d.", i + 1);
        labeledLine(fb, left, right, 100 + i * 80, num);
      }
      break;
    }

    case IDEA:
      labeledLine(fb, left, right, 100, "Idea:");
      labeledLine(fb, left, right, 180, nullptr);
      labeledLine(fb, left, right, 260, nullptr);
      break;
  }
}

Type next(Type t) {
  return (Type)(((int)t + 1) % TYPE_COUNT);
}

const char* name(Type t) {
  switch (t) {
    case NOTE:  return "note";
    case TASK:  return "task";
    case EVENT: return "event";
    case LIST:  return "list";
    case IDEA:  return "idea";
  }
  return "note";
}

}  // namespace templates
