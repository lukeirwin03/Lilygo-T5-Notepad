#include "display_manager.h"
#include "config.h"
#include <Arduino.h>
#include <cstring>

uint8_t *g_framebuffer = nullptr;

// --- Background refresh state (internal) ------------------------------------
static SemaphoreHandle_t s_refreshMutex = nullptr;
static TaskHandle_t      s_refreshTask  = nullptr;
static bool              s_dirty = false;
enum RefreshMode { REFRESH_LIVE, REFRESH_FULL_CLEAR };
static RefreshMode       s_mode = REFRESH_LIVE;

// The background refresh task (core 0). Watches the dirty flag + requested mode
// and performs one refresh, then loops. Never returns.
static void refreshTask(void* /*param*/) {
  while (true) {
    bool need = false;
    RefreshMode m = REFRESH_LIVE;
    xSemaphoreTake(s_refreshMutex, portMAX_DELAY);
    need = s_dirty;
    m = s_mode;
    s_dirty = false;
    s_mode = REFRESH_LIVE;   // consume the mode; next request starts fresh
    xSemaphoreGive(s_refreshMutex);
    if (need) {
      if (m == REFRESH_FULL_CLEAR) {
        Serial.println("[refresh] clear+redraw");
        display_mgr::clearAndRedraw();
      } else {
        display_mgr::partialRefresh1bitFull();
      }
    } else {
      vTaskDelay(1);
    }
  }
}

// 1-bit full-screen refresh using real framebuffer content.
//
// This is the live-drawing refresh path. It is the only correct way to use
// epd_draw_frame_1bit() for partial updates, for two reasons rooted in the
// driver:
//
//   1. The driver always drives the FULL panel width per row
//      (calc_epd_input_1bpp consumes every pixel in the row buffer). When the
//      refresh area is narrower than the screen, the driver zero-fills the
//      rest of each row with WHITE — which would erase any existing ink
//      outside the dirty x-band. The driver's only non-filling path is its
//      fast path (area.x == 0 && area.width == EPD_WIDTH), which uses our data
//      for the whole row. So we MUST refresh the full width.
//
//   2. The driver calls skip_row() for every row outside [area.y, area.y+h),
//      and on the ED047TC2 panel skip_row produces visible column artifacts.
//      So we MUST span the full height.
//
// Together that means a full-screen refresh. Because we feed real framebuffer
// content for every pixel, already-correct pixels (black-over-black,
// white-over-white) don't transition — so there's no flicker and no erasure;
// only newly drawn ink changes. Cost is a single 1-bit pass (~27ms at the
// default 50us/row) plus a few ms to build the buffer from the 4-bit fb.
static void refreshRegion1bitFull(DrawMode_t mode, int32_t time_us, int passes) {
  int bytesPerRow = EPD_WIDTH / 8;
  int bufSize = bytesPerRow * EPD_HEIGHT;
  uint8_t* temp = (uint8_t*)ps_malloc(bufSize);
  if (!temp) {
    // Fallback to a full greyscale refresh if allocation fails.
    display_mgr::fullRefresh();
    return;
  }
  // Convert the entire 4-bit framebuffer to 1-bit (1 = black, 0 = white).
  // Framebuffer packs 2 pixels/byte: odd x -> high nibble, even x -> low nibble
  // (matches epd_draw_pixel). 1-bit packs 8 pixels/byte, LSB = leftmost pixel
  // (the driver's own area mask keeps the LOW bits for the low-x pixels, so
  // within each byte the leftmost pixel is the LSB, not the MSB).
  //
  // Byte-pair swap: the driver's calc_epd_input_1bpp puts the FIRST input byte
  // of each 16-pixel group into the HIGH bits of the waveform word, which the
  // panel clocks to the RIGHT half of the group. (The working 4-bit path puts
  // the first byte in the LOW bits = left half, which is how we know.) So if we
  // wrote bytes in natural order, columns 0..7 would land at 8..15. Writing each
  // byte to index (b ^ 1) pre-swaps adjacent pairs so fb column x ends up at the
  // correct physical column.
  for (int row = 0; row < EPD_HEIGHT; row++) {
    uint8_t* rowPtr = temp + row * bytesPerRow;
    for (int b = 0; b < bytesPerRow; b++) {
      uint8_t byte = 0;
      for (int bit = 0; bit < 8; bit++) {
        int srcX = b * 8 + bit;
        size_t idx = (size_t)(row * EPD_WIDTH + srcX) / 2;
        uint8_t nib = (srcX & 1)
                    ? ((g_framebuffer[idx] >> 4) & 0x0F)
                    : (g_framebuffer[idx] & 0x0F);
        if (nib < 8) {
          byte |= (1 << bit);
        }
      }
      rowPtr[b ^ 1] = byte;
    }
  }
  Rect_t area;
  area.x = 0;
  area.y = 0;
  area.width = EPD_WIDTH;
  area.height = EPD_HEIGHT;
  epd_poweron();
  for (int p = 0; p < passes; p++) {
    epd_draw_frame_1bit(area, temp, mode, time_us);
  }
  epd_poweroff();
  free(temp);
}

namespace display_mgr {

bool begin() {
  if (!g_framebuffer) {
    g_framebuffer = (uint8_t *)ps_calloc(sizeof(uint8_t), EPD_WIDTH * EPD_HEIGHT / 2);
    if (!g_framebuffer) {
      Serial.println("[display] PSRAM alloc failed, falling back to internal RAM");
      g_framebuffer = (uint8_t *)calloc(sizeof(uint8_t), EPD_WIDTH * EPD_HEIGHT / 2);
    }
    if (!g_framebuffer) {
      Serial.println("[display] Framebuffer alloc failed!");
      return false;
    }
  }
  memset(g_framebuffer, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
  epd_init();
  // Initial clear cycle — the panel needs this on first power-up to
  // reach a known white state. Skipping it can leave the factory image.
  epd_poweron();
  epd_clear();
  epd_poweroff_all();
  return true;
}

void powerOn()  { epd_poweron(); }
void powerOff() { epd_poweroff_all(); }

void fullRefresh() {
  epd_poweron();
  epd_draw_grayscale_image(epd_full_screen(), g_framebuffer);
  epd_poweroff();
}

void clearAndRedraw() {
  // Full-screen clear cycle (flashes; fully erases ink to white), then a 1-bit
  // redraw (solid black, matching how live drawing renders). Used by Clear/Undo,
  // which must REMOVE ink. Both pieces are the same routines used elsewhere (the
  // clear cycle by Clear, the 1-bit redraw by drawing), so the combination is
  // stable — and the 1-bit redraw is dark instead of the pale grayscale look.
  Rect_t area;
  area.x = 0;
  area.y = 0;
  area.width = EPD_WIDTH;
  area.height = EPD_HEIGHT;
  epd_poweron();
  epd_clear_area(area);      // clear cycle: flashes, drives the screen to white
  epd_poweroff();
  partialRefresh1bitFull(config::SOLID_REFRESH_PASSES);  // 1-bit redraw of the fb (own power on/off)
}

void partialRefresh1bitFull(int passes) {
  refreshRegion1bitFull(BLACK_ON_WHITE, config::LIVE_REFRESH_TIME_US, passes);
}

uint8_t* framebuffer() { return g_framebuffer; }

void requestLive() {
  xSemaphoreTake(s_refreshMutex, portMAX_DELAY);
  s_dirty = true;
  // Drawing only ADDS ink, so a live refresh can't erase. If an erase is
  // already pending (Clear/Undo), don't drop it — escalate to a full clear so
  // the erased pixels actually get erased.
  if (s_mode != REFRESH_LIVE) s_mode = REFRESH_FULL_CLEAR;
  xSemaphoreGive(s_refreshMutex);
}

void requestClearRedraw() {
  xSemaphoreTake(s_refreshMutex, portMAX_DELAY);
  s_dirty = true;
  s_mode = REFRESH_FULL_CLEAR;
  xSemaphoreGive(s_refreshMutex);
}

void startRefreshTask() {
  s_refreshMutex = xSemaphoreCreateMutex();
  if (xTaskCreatePinnedToCore(refreshTask, "refresh", 8192, nullptr, 1, &s_refreshTask, 0) != pdPASS) {
    s_refreshTask = nullptr;
    Serial.println("[display] FAILED to create refresh task — the screen won't update!");
  } else {
    Serial.println("[display] refresh task launched on core 0");
  }
}

} // namespace display_mgr
