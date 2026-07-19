#pragma once

// Note templates: preset page types (Note/Task/Event/List/Idea) that draw a
// visible guide form in the writing area and tag the note with a type for the
// homelab (so it knows how to parse the captured strokes). The forms are chrome
// (drawn, not captured); only the user's writing is exported as strokes.
namespace templates {
  enum Type { NOTE = 0, TASK = 1, EVENT = 2, LIST = 3, IDEA = 4 };
  constexpr int TYPE_COUNT = 5;

  // Draw the guide form for this type into the framebuffer's writing area.
  // Called as part of drawChrome.
  void drawForm(Type t);

  // Cycle to the next template type (wraps NOTE -> TASK -> ... -> IDEA -> NOTE).
  Type next(Type t);

  // Short lowercase name for export/logging ("note", "task", "event", ...).
  const char* name(Type t);
}
