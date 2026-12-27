// Draws the flat things on top of a picture: boxes with round corners, words and arrows. For panels, menus and dialogs.
#pragma once

#include <array>
#include <functional>
#include <optional>
#include <string_view>

#include "engine/platform.h"

namespace engine {

using Colour4 = std::array<float, 4>;

class Pen {
public:
  static constexpr Colour4 GROUND{0.085f, 0.09f, 0.10f, 0.86f}, HOVER{1, 1, 1, 0.06f}, WORDS{0.90f, 0.91f, 0.92f, 1}, QUIET{0.62f, 0.64f, 0.67f, 1}, RAIL{0.27f, 0.28f, 0.31f, 1},
    BRIGHT{0.85f, 0.47f, 0.13f, 1}, CHOSEN{0.85f, 0.47f, 0.13f, 0.28f}, KNOB{0.95f, 0.95f, 0.95f, 1}, PRESS{0.20f, 0.21f, 0.23f, 1}, PRESS_LIT{0.33f, 0.34f, 0.37f, 1};

  /** What to draw with, all of it before dense() and from the left top of the area. */
  class Page {
  public:
    void box(float x, float y, float w, float h, const Colour4& colour, float round) const;
    void text(float x, float base, std::string_view words, const Colour4& colour) const;
    void arrow(float x, float y, float size, const Colour4& colour, bool down) const;          // to the right if it is not down
  private:
    friend class Pen;
    Page(Picture& picture_, float across_, float down_, float dense_) : picture(picture_), across(across_), high(down_), dense(dense_) {}
    void put(float x, float y, float w, float h, const Colour4& colour, float round, float kind, const Colour4& cell) const;
    Picture& picture;
    float across, high, dense;
  };

  explicit Pen(Window& window);
  ~Pen();
  Pen(const Pen&) = delete;
  Pen& operator=(const Pen&) = delete;

  /** On this part of the picture, before dense(). Nothing if that does not fit in the window. */
  void draw(Frame& frame, Texture on, float left, float top, float wide, float high, const std::function<void(const Page&)>& paint);
  static float wideOf(std::string_view words);    // before dense()

private:
  Window& window;
  Texture letters;
  std::optional<Program> program;
};

}  // namespace engine
