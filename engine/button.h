// A round button on top of the picture, at its right bottom, that is on or off: a thing turning on a stand.
#pragma once

#include <array>
#include <optional>

#include "engine/platform.h"

namespace engine {

class Button {
public:
  explicit Button(Window& window_) : window(window_) {}
  /** Whether it looks different now: it was clicked, or the pointer came or went. */
  bool update(const Input& input);
  void draw(Frame& frame, Texture on_);

  bool on = false;

private:
  std::array<int, 4> area() const;                // left, top, width, height

  Window& window;
  std::optional<Program> program;
  bool under = false;                             // the pointer is on it
};

}  // namespace engine
