// A panel on top of the picture, at its left top: headings that fold, under each its sliders, and below those a list to pick from.
#pragma once

#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "engine/pen.h"
#include "engine/platform.h"

namespace engine {

class Panel {
public:
  /** Something to slide, in degrees; those with the same group stand under one heading. */
  struct Slider { std::string group, name; float least = 0, most = 0; float* by = nullptr; };
  /** Something to pick from, under a heading of its own; it can be dragged into another order. No names: there is no list. */
  struct List { std::string heading; std::vector<std::string> names; std::size_t chosen = 0; };
  struct Answer { bool looks = false, moved = false; std::optional<std::size_t> picked, meant, from; std::size_t to = 0; };          // it looks different; something was moved with it; which name was clicked; and with the right button; the one that was dragged, and which it is to be now

  Panel(Window& window_, Pen& pen_) : window(window_), pen(pen_) {}
  Panel(const Panel&) = delete;
  Panel& operator=(const Panel&) = delete;

  Answer update(const Input& input, std::span<const Slider> sliders, const List& list, float seconds);
  void draw(Frame& frame, Texture on, std::span<const Slider> sliders, const List& list);
  bool under() const { return over >= 0; }        // the pointer is on it

  std::set<std::string> folded;

private:
  enum class Kind { Heading, Slide, Level, Name, End };
  struct Row { Kind kind; float top, high; std::size_t which; std::string group; };          // which: the slider, for Level the first one of its group, or the name
  std::vector<Row> rows(std::span<const Slider> sliders, const List& list);

  Window& window;
  Pen& pen;
  int over = -1, held = -1;                       // the row the pointer is on, -1 for none; the slider that is held
  std::size_t first = 0;                          // how far the list is scrolled
  float wheel = 0;
  std::optional<std::size_t> pressed;             // the name the left button went down on
  float pressedAt = 0, grabbed = 0; bool dragging = false;         // where the pointer was then, in the panel and on that name
  std::size_t to = 0;                             // which place it would get now
  std::vector<float> places;                      // how far down the list each name is drawn: they slide to where they belong
  bool looked = false; std::optional<std::size_t> meant;          // the right button was held; the name it was pressed on
};

}  // namespace engine
