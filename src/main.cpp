#include <Arduino.h>
#include "config.h"
#include "display_manager.h"
#include "touch_input.h"
#include "brush.h"
#include "undo_stack.h"
#include "ui.h"
#include "strokes.h"
#include "templates.h"

// The one and only brush instance. Color and thickness come from config.h
// so they're easy to tune without digging through the code.
static Brush brush(config::BRUSH_COLOR_DEFAULT, config::BRUSH_THICKNESS_DEFAULT);

// The current note's template (forms + export type). Cycled by the New button.
static templates::Type currentType = templates::NOTE;

// --- Self-test pattern (diagnostics) ----------------------------------------
// Draws a known, asymmetric pattern into the framebuffer so we can compare how
// it renders via the grayscale path (known-good) vs. the 1-bit path. Any
// difference between the two reveals a 1-bit mapping bug.
//
// Pattern: a black border hugging all four edges, a solid square at TOP-LEFT,
// a solid square at BOTTOM-RIGHT, and two diagonals forming an X. This makes
// horizontal/vertical flips, byte-pair swaps, and shifts all easy to spot.
static void drawSelfTestPattern() {
  uint8_t* fb = display_mgr::framebuffer();
  int W = display_mgr::width();
  int H = display_mgr::height();
  // Start from white.
  memset(fb, 0xFF, (size_t)W * H / 2);
  // Black border hugging all four edges.
  brush.lineFromTo(fb, 0, 0, W - 1, 0);
  brush.lineFromTo(fb, 0, H - 1, W - 1, H - 1);
  brush.lineFromTo(fb, 0, 0, 0, H - 1);
  brush.lineFromTo(fb, W - 1, 0, W - 1, H - 1);
  // Solid square at TOP-LEFT (about x=20..59, y=20..59).
  for (int y = 20; y < 60; y++) brush.lineFromTo(fb, 20, y, 59, y);
  // Solid square at BOTTOM-RIGHT (about x=W-60..W-21, y=H-60..H-21).
  for (int y = H - 60; y < H - 20; y++) brush.lineFromTo(fb, W - 60, y, W - 21, y);
  // Two diagonals forming an X.
  brush.lineFromTo(fb, 0, 0, W - 1, H - 1);
  brush.lineFromTo(fb, W - 1, 0, 0, H - 1);
}

static void runSelfTest() {
  Serial.println("[selftest] Drawing pattern: border + TL/BR squares + X diagonals.");
  drawSelfTestPattern();

  // Confirm the top/bottom borders actually made it into the framebuffer.
  // Each fb byte holds 2 pixels; an all-black row is all 0x00.
  uint8_t* fb = display_mgr::framebuffer();
  int W = display_mgr::width();
  int H = display_mgr::height();
  int stride = W / 2;
  Serial.printf("[selftest] fb row 0  first 4 bytes (top border, expect 00 00 00 00): %02X %02X %02X %02X\n",
                fb[0], fb[1], fb[2], fb[3]);
  Serial.printf("[selftest] fb row %d first 4 bytes (bottom border, expect 00 00 00 00): %02X %02X %02X %02X\n",
                H - 1, fb[(H - 1) * stride], fb[(H - 1) * stride + 1],
                fb[(H - 1) * stride + 2], fb[(H - 1) * stride + 3]);

  Serial.println("[selftest] STEP 1: GRAYSCALE refresh (known-good). Study screen for ~4s.");
  display_mgr::fullRefresh();
  delay(4000);
  Serial.println("[selftest] STEP 2: 1-BIT refresh (fast path). COMPARE to step 1.");
  display_mgr::partialRefresh1bitFull();
  delay(4000);
  Serial.println("[selftest] Done. You can draw on top of the pattern; touch coords are logged.");
}

// --- Notepad UI: dotted grid + left toolbar ---------------------------------

// Exclusive left x that a stroke's touch point may use. It leaves a margin
// equal to the brush radius to the right of the toolbar, so the round stamp
// never spills onto the buttons.
static int drawAreaLeft() {
  return config::TOOLBAR_WIDTH + brush.thickness();
}

// Dotted writing grid covering the area to the right of the toolbar.
static void drawDottedGrid() {
  uint8_t* fb = display_mgr::framebuffer();
  int W = display_mgr::width();
  int H = display_mgr::height();
  int left = config::TOOLBAR_WIDTH;
  for (int y = 0; y < H; y += config::GRID_SPACING) {
    for (int x = left; x < W; x += config::GRID_SPACING) {
      // 2x2 black dot — single pixels are too faint on e-paper.
      epd_draw_pixel(x,     y,     0, fb);
      epd_draw_pixel(x + 1, y,     0, fb);
      epd_draw_pixel(x,     y + 1, 0, fb);
      epd_draw_pixel(x + 1, y + 1, 0, fb);
    }
  }
}


// Paint the static UI: white background + dotted grid + buttons.
// Called at startup and after a Clear.
static void drawChrome() {
  uint8_t* fb = display_mgr::framebuffer();
  memset(fb, 0xFF, (size_t)display_mgr::width() * display_mgr::height() / 2);
  drawDottedGrid();
  templates::drawForm(currentType);
  ui::drawAll();
}

static void doClear() {
  Serial.println("[ui] Clear");
  undo_stack::clear();   // Clear is a full reset (not undoable)
  strokes::clear();
  drawChrome();
}

static void doUndo() {
  if (undo_stack::undo()) {
    strokes::undo();             // keep captured strokes in sync with the screen
    Serial.println("[ui] Undo");
    display_mgr::requestClearRedraw();
  } else {
    Serial.println("[ui] Undo (nothing to undo)");
  }
}

// Start a fresh note on the next template (cycles Note -> Task -> Event -> List
// -> Idea -> Note). The current note is discarded (notes are meant to be sent
// to the homelab, not stored on the device).
static void doNew() {
  currentType = templates::next(currentType);
  Serial.printf("[ui] New note (template: %s)\n", templates::name(currentType));
  undo_stack::clear();
  strokes::clear();
  drawChrome();
}

// Touch state — must persist across loop() calls so we can connect each new
// sample point to the previous one with a line. If we forget "where we
// just were," every touch sample would draw a separate dot.
static int16_t lastX = -1, lastY = -1;
static bool   hasLast = false;
static unsigned long lastTouchMs = 0;   // millis() of the last real touch event
static bool   drawing = false;          // true while the current touch sequence is a drawing stroke (vs a button tap)

void setup() {
  Serial.begin(115200);
  delay(300);   // give the serial monitor time to attach
  Serial.println();
  Serial.println("=========================================");
  Serial.println(" T5 Notepad");
  Serial.println("=========================================");

  // Display init also allocates the framebuffer in PSRAM and clears the
  // panel to white. If this fails, the rest of the program is pointless.
  if (!display_mgr::begin()) {
    Serial.println("[main] Display init failed — halting");
    while (true) { delay(1000); }   // spin so we don't burn power cycling
  }

  // Touch is best-effort: drawing still works without it, just nothing to draw.
  if (!touch_input::begin()) {
    Serial.println("[main] Touch init failed — continuing anyway");
  }

  // Allocate the undo buffer, then show the notepad UI (or the self-test).
  if (!undo_stack::begin()) {
    Serial.println("[main] Undo buffer allocation failed; undo disabled");
  }
  strokes::begin();
  ui::init();
  // Launch the background refresh task first — it creates the mutex that the
  // request*() calls below rely on. (Core 0; idles until a refresh is requested.)
  display_mgr::startRefreshTask();
  if (config::SELFTEST_ON_BOOT) {
    runSelfTest();
  } else {
    drawChrome();
    display_mgr::partialRefresh1bitFull(config::SOLID_REFRESH_PASSES);   // multi-pass so the chrome is solid dark
  }
  Serial.println("[main] Ready. Draw right of the toolbar; tap Clear/Undo on the left.");
}

// Serialize the captured strokes to JSON (the export contract with the homelab)
// and print to serial. Triggered by typing "dump" in the serial monitor.
static void dumpStrokesJson() {
  String json;
  json.reserve(4096);
  json += "{\"device\":\"t5-notepad\",\"type\":\"";
  json += templates::name(currentType);
  json += "\",\"strokes\":[";
  int n = strokes::count();
  for (int s = 0; s < n; s++) {
    int len = 0;
    const strokes::Point* pts = strokes::strokePoints(s, len);
    if (!pts) continue;
    if (s > 0) json += ',';
    json += '[';
    for (int p = 0; p < len; p++) {
      if (p > 0) json += ',';
      json += '[';
      json += pts[p].x;
      json += ',';
      json += pts[p].y;
      json += ']';
    }
    json += ']';
  }
  json += "]}";
  Serial.printf("[dump] %d strokes:\n", n);
  Serial.println(json);
}

void loop() {
  // Serial command: type "dump" + Enter in the monitor to print the captured
  // strokes as JSON (verify capture before networking is wired up).
  static String serialBuf;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n') {
      serialBuf.trim();
      if (serialBuf == "dump") {
        dumpStrokesJson();
      } else if (serialBuf.length() > 0) {
        Serial.printf("[cmd] unknown command: \"%s\" (try: dump)\n", serialBuf.c_str());
      }
      serialBuf = "";
    } else if (c != '\r') {
      serialBuf += c;
    }
  }

  int16_t x, y;
  if (touch_input::poll(x, y)) {
    lastTouchMs = millis();
    if (!hasLast) {
      // ---- Finger-down: a button, a stroke, or empty chrome? ----
      int btn = ui::hitTest(x, y);
      const char* region =
          (btn == ui::BTN_CLEAR) ? "Clear" :
          (btn == ui::BTN_UNDO)  ? "Undo"  :
          (btn == ui::BTN_NEW)   ? "New"   :
          (x >= drawAreaLeft())  ? "draw"  : "margin";
      Serial.printf("[touch] down (%d,%d) -> %s [undo avail: %d]\n",
                    x, y, region, undo_stack::available());

      if (btn == ui::BTN_CLEAR) {
        // Clear erases ink, so request a full clear-cycle refresh.
        doClear();
        display_mgr::requestClearRedraw();
        hasLast = true;
        drawing = false;
      } else if (btn == ui::BTN_UNDO) {
        // Undo removes the last stroke (restores the bitmap snapshot and pops
        // the captured stroke), then refreshes.
        doUndo();
        hasLast = true;
        drawing = false;
      } else if (btn == ui::BTN_NEW) {
        // Cycle to the next template and start a fresh note.
        doNew();
        display_mgr::requestClearRedraw();
        hasLast = true;
        drawing = false;
      } else if (x >= drawAreaLeft()) {
        // New stroke: snapshot for undo, start capturing it, then stamp the
        // first dot. Drawing only ADDS ink, so the fast 1-bit refresh is correct.
        undo_stack::push();
        strokes::beginStroke();
        strokes::addPoint(x, y);
        brush.stamp(display_mgr::framebuffer(), x, y);
        lastX = x; lastY = y;
        hasLast = true;
        drawing = true;
        display_mgr::requestLive();
      } else {
        // Empty toolbar space or the margin next to it: ignore so the stamp
        // can't spill onto the buttons. Consume the touch so it doesn't start
        // a stroke if the finger slides right into the writing area afterward.
        hasLast = true;
        drawing = false;
      }
    } else if (drawing && x >= drawAreaLeft()) {
      // ---- Continuing a stroke: record the point and connect to the previous one. ----
      strokes::addPoint(x, y);
      brush.lineFromTo(display_mgr::framebuffer(), lastX, lastY, x, y);
      lastX = x; lastY = y;
      display_mgr::requestLive();
    }
  } else {
    // The GT911 reports ~80 frames/sec, so between frames poll() returns false
    // even when the finger is still down. Wait through brief gaps before
    // declaring the stroke over — otherwise we get dotted lines.
    if (hasLast && (millis() - lastTouchMs > 125)) {
      if (drawing) strokes::endStroke();   // finalize the captured stroke
      hasLast = false;
      drawing = false;
    }
  }
}
