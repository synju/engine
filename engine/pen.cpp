#include "engine/pen.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace engine {

namespace {
constexpr std::uint32_t PANEL_AT[] = {
#include "shaders/panel.vert.inc"
};
constexpr std::uint32_t PANEL[] = {
#include "shaders/panel.frag.inc"
};
#include "engine/letters.inc"

constexpr float TEXT = 14;                        // how high the letters are, before dense()
}  // namespace

float Pen::wideOf(std::string_view words) {
  float wide = 0;
  for (const char one : words) wide += STEPS[std::clamp(one - 32, 0, CELLS - 1)];
  return wide * TEXT / LETTER;
}

Pen::Pen(Window& window_) : window(window_), letters(window_.texture({.width = CELL_WIDE, .height = CELL_HIGH * CELLS, .dots = Dots::One})) { window.fill(letters, LETTERS, sizeof LETTERS); }

Pen::~Pen() { window.drop(letters); }

void Pen::draw(Frame& frame, Texture on, float left, float top, float wide, float high, const std::function<void(const Page&)>& paint) {
  if (!program) program = window.program(PANEL_AT, PANEL, {.over = Drawn::Over::Cover, .dots = window.about(on).dots, .colourTextures = 1});
  const float dense = window.dense();
  const auto dots = [&](float one) { return static_cast<int>(std::lround(one * dense)); };
  const std::array<int, 4> area{dots(left), dots(top), dots(wide), dots(high)};
  if (area[0] + area[2] > window.width() || area[1] + area[3] > window.height()) return;
  frame.draw({.colour = on, .area = area}, [&](Picture& picture) {
    const std::array read{Read{letters, Reads::Once}};
    picture.use(*program);
    picture.colourTextures(0, read);
    paint(Page(picture, static_cast<float>(area[2]), static_cast<float>(area[3]), dense));
  });
}

// In dots of the window.
void Pen::Page::put(float x, float y, float w, float h, const Colour4& colour, float round, float kind, const Colour4& cell) const {
  struct Told { Colour4 colour, cell; float size[2], round, kind; };
  const float place[4] = {x / across, y / high, w / across, h / high};
  const Told told{colour, cell, {w, h}, round, kind};
  picture.forCorners(0, place, sizeof place);
  picture.forColours(0, &told, sizeof told);
  picture.draw(4);
}

void Pen::Page::box(float x, float y, float w, float h, const Colour4& colour, float round) const { put(x * dense, y * dense, w * dense, h * dense, colour, round * dense, 0, {}); }

void Pen::Page::arrow(float x, float y, float size, const Colour4& colour, bool down) const { put(x * dense, y * dense, size * dense, size * dense, colour, down ? 1 : 0, 2, {}); }

void Pen::Page::text(float x, float base, std::string_view words, const Colour4& colour) const {
  const float scale = TEXT * dense / LETTER, y = std::round(base * dense) - LETTER_BASE * scale;
  float at = std::round(x * dense);
  for (const char one : words) {
    const int k = std::clamp(one - 32, 0, CELLS - 1);
    const float above = (static_cast<float>(k * CELL_HIGH) + 0.5f) / static_cast<float>(CELL_HIGH * CELLS), below = (static_cast<float>((k + 1) * CELL_HIGH) - 0.5f) / static_cast<float>(CELL_HIGH * CELLS);
    if (k) put(at - LETTER_LEFT * scale, y + 0.5f * scale, static_cast<float>(CELL_WIDE) * scale, static_cast<float>(CELL_HIGH - 1) * scale, colour, LETTER_REACH * 2 * scale, 1, {0, above, 1, below});
    at += STEPS[k] * scale;
  }
}

}  // namespace engine
