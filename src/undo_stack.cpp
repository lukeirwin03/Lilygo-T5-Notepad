#include "undo_stack.h"
#include "display_manager.h"
#include "epd_driver.h"   // EPD_WIDTH, EPD_HEIGHT
#include "config.h"
#include <Arduino.h>
#include <cstring>

namespace {
  constexpr int N = config::UNDO_DEPTH;
  uint8_t* slots[N] = {0};
  int top = 0;       // index of the next slot to write
  int count = 0;     // number of valid snapshots
  bool ready = false;
  size_t fbSize = 0;
}

namespace undo_stack {

bool begin() {
  fbSize = (size_t)EPD_WIDTH * EPD_HEIGHT / 2;
  for (int i = 0; i < N; i++) {
    slots[i] = (uint8_t*)ps_malloc(fbSize);
    if (!slots[i]) {
      Serial.printf("[undo] PSRAM alloc failed at slot %d; undo disabled\n", i);
      for (int j = 0; j < i; j++) { free(slots[j]); slots[j] = nullptr; }
      ready = false;
      return false;
    }
  }
  ready = true;
  Serial.printf("[undo] ready: %d slots x %u bytes\n", N, (unsigned)fbSize);
  return true;
}

void push() {
  if (!ready) return;
  memcpy(slots[top], display_mgr::framebuffer(), fbSize);
  top = (top + 1) % N;
  if (count < N) count++;
}

bool undo() {
  if (!ready || count == 0) return false;
  top = (top - 1 + N) % N;
  count--;
  memcpy(display_mgr::framebuffer(), slots[top], fbSize);
  return true;
}

int available() { return count; }

void clear() {
  top = 0;
  count = 0;
}

}  // namespace undo_stack
