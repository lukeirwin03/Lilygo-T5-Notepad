#pragma once

// Undo buffer: a small ring of full-framebuffer snapshots in PSRAM.
// Call push() before each stroke and before a clear; call undo() to pop the
// most recent snapshot back into the framebuffer.
namespace undo_stack {
  // Allocate the snapshot buffers. Call once at startup. Returns false (and
  // leaves undo disabled) if PSRAM allocation fails.
  bool begin();
  // Snapshot the current framebuffer into the ring. Oldest entry is dropped
  // when the ring is full.
  void push();
  // Restore the most recent snapshot to the framebuffer. Returns true if an
  // entry was available and restored.
  bool undo();
  // Number of snapshots currently stored.
  int available();
  // Discard all snapshots (used by Clear, which is a full reset).
  void clear();
}
