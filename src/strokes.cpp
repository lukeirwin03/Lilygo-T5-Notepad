#include "strokes.h"
#include <Arduino.h>

namespace {
  constexpr int POINT_CAP  = 10000;   // ~40 KB in PSRAM; plenty for a page
  constexpr int STROKE_CAP = 500;
  strokes::Point* pool = nullptr;
  int poolLen = 0;
  int strokeStart[STROKE_CAP];
  int strokeLen[STROKE_CAP];
  int strokeCount = 0;
  int curStart = 0;   // pool index where the in-progress stroke began
  bool ready = false;
}

namespace strokes {

bool begin() {
  pool = (Point*)ps_malloc(sizeof(Point) * POINT_CAP);
  if (!pool) {
    Serial.println("[strokes] PSRAM alloc failed; stroke capture disabled");
    ready = false;
    return false;
  }
  ready = true;
  poolLen = 0;
  strokeCount = 0;
  curStart = 0;
  Serial.printf("[strokes] ready: %d points\n", POINT_CAP);
  return true;
}

void beginStroke() {
  if (!ready) return;
  curStart = poolLen;
}

void addPoint(int16_t x, int16_t y) {
  if (!ready || poolLen >= POINT_CAP) return;   // pool full -> drop (rare)
  pool[poolLen].x = x;
  pool[poolLen].y = y;
  poolLen++;
}

void endStroke() {
  if (!ready) return;
  int len = poolLen - curStart;
  if (len > 0 && strokeCount < STROKE_CAP) {
    strokeStart[strokeCount] = curStart;
    strokeLen[strokeCount] = len;
    strokeCount++;
    Serial.printf("[strokes] stroke #%d ended (%d points)\n", strokeCount, len);
  }
}

bool undo() {
  if (!ready || strokeCount == 0) return false;
  strokeCount--;
  poolLen = strokeStart[strokeCount];   // rewind the pool past this stroke
  return true;
}

void clear() {
  poolLen = 0;
  strokeCount = 0;
  curStart = 0;
}

int count() { return strokeCount; }

const Point* strokePoints(int i, int& outLen) {
  if (!ready || i < 0 || i >= strokeCount) {
    outLen = 0;
    return nullptr;
  }
  outLen = strokeLen[i];
  return pool + strokeStart[i];
}

}  // namespace strokes
