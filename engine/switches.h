// A panel on top of the picture, at its right top: things to switch on and off, under headings that fold. A heading has a switch for
// all that is under it.
#pragma once

#include <cstddef>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "engine/pen.h"
#include "engine/platform.h"

namespace engine {

class Switches {
public:
  /** Those with the same group stand under one heading. */
  struct Switch { std::string group, name; bool on = true; };
  struct Answer { bool looks = false, switched = false; };       // it looks different; something was switched

  Switches(Window& window_, Pen& pen_) : window(window_), pen(pen_) {}
  Switches(const Switches&) = delete;
  Switches& operator=(const Switches&) = delete;

  Answer update(const Input& input, std::span<Switch> all);
  void draw(Frame& frame, Texture on, std::span<const Switch> all);
  bool under() const { return over >= 0; }        // the pointer is on it

  std::set<std::string> folded;

private:
  struct Row { bool heading; float top, high; std::size_t which; };          // which: the switch, for a heading the first one under it
  std::vector<Row> rows(std::span<const Switch> all);        // those that are seen
  float left() const;

  Window& window;
  Pen& pen;
  int over = -1;                                  // the row the pointer is on, -1 for none
  std::size_t first = 0, many = 0;                // how far it is scrolled, of how many rows
  float wheel = 0;
};

}  // namespace engine
