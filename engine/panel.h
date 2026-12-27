// A panel on top of the picture, at its left top: headings that fold, and under each its sliders.
#pragma once

#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "engine/platform.h"

namespace engine {

class Panel {
public:
  /** Something to slide, in degrees; those with the same group stand under one heading. */
  struct Slider { std::string group, name; float least = 0, most = 0; float* by = nullptr; };
  struct Answer { bool looks = false, moved = false; };          // it looks different; something was moved with it

  explicit Panel(Window& window);
  ~Panel();
  Panel(const Panel&) = delete;
  Panel& operator=(const Panel&) = delete;

  Answer update(const Input& input, std::span<const Slider> sliders);
  void draw(Frame& frame, Texture on, std::span<const Slider> sliders);
  bool under() const { return over >= 0; }        // the pointer is on it

  std::set<std::string> folded;

private:
  enum class Kind { Heading, Slide, Level };
  struct Row { Kind kind; float top, high; std::size_t slider; };          // slider: for a heading and Level the first one of its group
  static std::vector<Row> rows(std::span<const Slider> sliders, const std::set<std::string>& folded);

  Window& window;
  Texture letters;
  std::optional<Program> program;
  int over = -1, held = -1;                       // the row the pointer is on, -1 for none; the slider that is held
};

}  // namespace engine
