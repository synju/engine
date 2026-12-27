#include "engine/panel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace engine {

namespace {
constexpr std::uint32_t PANEL_AT[] = {
#include "shaders/panel.vert.inc"
};
constexpr std::uint32_t PANEL[] = {
#include "shaders/panel.frag.inc"
};
#include "engine/letters.inc"

// All before dense().
constexpr float AWAY = 16, WIDE = 280, SIDE = 16, ROUND = 10;
constexpr float HEADING = 42, SLIDE = 50, LEVEL = 44, TRACK = 35, TEXT = 14;          // TRACK: how far down its row a slider is

using Colour4 = std::array<float, 4>;
constexpr Colour4 GROUND{0.085f, 0.09f, 0.10f, 0.86f}, HOVER{1, 1, 1, 0.06f}, WORDS{0.90f, 0.91f, 0.92f, 1}, QUIET{0.62f, 0.64f, 0.67f, 1}, RAIL{0.27f, 0.28f, 0.31f, 1}, FULL_{0.85f, 0.47f, 0.13f, 1}, KNOB{0.95f, 0.95f, 0.95f, 1};

float wideOf(std::string_view words, float size) {
  float wide = 0;
  for (const char one : words) wide += STEPS[std::clamp(one - 32, 0, CELLS - 1)];
  return wide * size / LETTER;
}
}  // namespace

Panel::Panel(Window& window_) : window(window_), letters(window_.texture({.width = CELL_WIDE, .height = CELL_HIGH * CELLS, .dots = Dots::One})) { window.fill(letters, LETTERS, sizeof LETTERS); }

Panel::~Panel() { window.drop(letters); }

std::vector<Panel::Row> Panel::rows(std::span<const Slider> sliders, const std::set<std::string>& folded) {
  std::vector<Row> all; float top = 0;
  const auto add = [&](Kind kind, float high, std::size_t slider) { all.push_back({kind, top, high, slider}); top += high; };
  std::set<std::string> done;
  for (std::size_t k = 0; k < sliders.size(); k++) {
    if (!done.insert(sliders[k].group).second) continue;
    add(Kind::Heading, HEADING, k);
    if (folded.contains(sliders[k].group)) continue;
    for (std::size_t j = k; j < sliders.size(); j++) if (sliders[j].group == sliders[k].group) add(Kind::Slide, SLIDE, j);
    add(Kind::Level, LEVEL, k);
  }
  return all;
}

Panel::Answer Panel::update(const Input& input, std::span<const Slider> sliders) {
  Answer answer;
  const float x = input.pointerX / window.dense() - AWAY, y = input.pointerY / window.dense() - AWAY;
  const std::vector<Row> all = rows(sliders, folded);
  if (!input.grab || held >= static_cast<int>(sliders.size())) { answer.looks |= held >= 0; held = -1; }
  int now = -1;
  if (held < 0 && !input.turn && !input.look && x >= 0 && x < WIDE)
    for (std::size_t k = 0; k < all.size(); k++) if (y >= all[k].top && y < all[k].top + all[k].high) now = static_cast<int>(k);
  if (held < 0) { answer.looks |= now != over; over = now; }
  if (now >= 0 && input.press) {
    const Row& row = all[static_cast<std::size_t>(now)];
    const std::string& group = sliders[row.slider].group;
    answer.looks = true;
    if (row.kind == Kind::Heading) { if (!folded.erase(group)) folded.insert(group); }
    else if (row.kind == Kind::Slide) held = static_cast<int>(row.slider);
    else for (const Slider& one : sliders) if (one.group == group && *one.by != 0) { *one.by = 0; answer.moved = true; }
  }
  if (held >= 0) {
    const Slider& one = sliders[static_cast<std::size_t>(held)];
    float to = one.least + std::clamp((x - SIDE) / (WIDE - 2 * SIDE), 0.0f, 1.0f) * (one.most - one.least);
    if (std::abs(to) < (one.most - one.least) * 0.012f) to = 0;             // easy to put back straight
    if (to != *one.by) { *one.by = to; answer.moved = answer.looks = true; }
  }
  return answer;
}

void Panel::draw(Frame& frame, Texture on, std::span<const Slider> sliders) {
  const std::vector<Row> all = rows(sliders, folded);
  if (all.empty()) return;
  if (!program) program = window.program(PANEL_AT, PANEL, {.over = Drawn::Over::Cover, .dots = window.about(on).dots, .colourTextures = 1});
  const float dense = window.dense(), high = all.back().top + all.back().high;
  const std::array<int, 4> area{static_cast<int>(std::lround(AWAY * dense)), static_cast<int>(std::lround(AWAY * dense)), static_cast<int>(std::lround(WIDE * dense)), static_cast<int>(std::lround(high * dense))};
  if (area[0] + area[2] > window.width() || area[1] + area[3] > window.height()) return;       // the window is too small for it
  const float across = static_cast<float>(area[2]), down = static_cast<float>(area[3]);
  frame.draw({.colour = on, .area = area}, [&](Picture& picture) {
    const std::array read{Read{letters, Reads::Once}};
    picture.use(*program);
    picture.colourTextures(0, read);
    struct Told { Colour4 colour, cell; float size[2], round, kind; };
    // In dots of the window from here on.
    const auto put = [&](float x, float y, float w, float h, const Colour4& colour, float round, float kind = 0, const Colour4& cell = {}) {
      const float place[4] = {x / across, y / down, w / across, h / down};
      const Told told{colour, cell, {w, h}, round, kind};
      picture.forCorners(0, place, sizeof place);
      picture.forColours(0, &told, sizeof told);
      picture.draw(4);
    };
    const auto box = [&](float x, float y, float w, float h, const Colour4& colour, float round) { put(x * dense, y * dense, w * dense, h * dense, colour, round * dense); };
    const auto text = [&](float x, float base, std::string_view words, const Colour4& colour) {
      const float scale = TEXT * dense / LETTER, y = std::round(base * dense) - LETTER_BASE * scale;
      float at = std::round(x * dense);
      for (const char one : words) {
        const int k = std::clamp(one - 32, 0, CELLS - 1);
        const float first = (static_cast<float>(k * CELL_HIGH) + 0.5f) / static_cast<float>(CELL_HIGH * CELLS), last = (static_cast<float>((k + 1) * CELL_HIGH) - 0.5f) / static_cast<float>(CELL_HIGH * CELLS);
        if (k) put(at - LETTER_LEFT * scale, y + 0.5f * scale, static_cast<float>(CELL_WIDE) * scale, static_cast<float>(CELL_HIGH - 1) * scale, colour, LETTER_REACH * 2 * scale, 1, {0, first, 1, last});
        at += STEPS[k] * scale;
      }
    };

    box(0, 0, WIDE, high, GROUND, ROUND);
    for (std::size_t k = 0; k < all.size(); k++) {
      const Row& row = all[k];
      const Slider& one = sliders[row.slider];
      const bool lit = static_cast<int>(k) == over;
      if (row.kind == Kind::Heading) {
        if (lit) box(4, row.top + 4, WIDE - 8, row.high - 8, HOVER, ROUND - 4);
        const float middle = row.top + row.high / 2;
        put((SIDE - 1) * dense, (middle - 6) * dense, 12 * dense, 12 * dense, WORDS, folded.contains(one.group) ? 0 : 1, 2);
        text(SIDE + 20, middle + 5, one.group, WORDS);
      } else if (row.kind == Kind::Slide) {
        const bool now = held == static_cast<int>(row.slider);
        text(SIDE, row.top + 18, one.name, lit || now ? WORDS : QUIET);
        char number[16]; std::snprintf(number, sizeof number, "%.0f\x7f", static_cast<double>(std::round(*one.by) + 0.0f));
        text(WIDE - SIDE - wideOf(number, TEXT), row.top + 18, number, WORDS);
        const auto place = [&](float by) { return SIDE + std::clamp((by - one.least) / std::max(one.most - one.least, 1e-3f), 0.0f, 1.0f) * (WIDE - 2 * SIDE); };
        const float y = row.top + TRACK, zero = place(0), here = place(*one.by), knob = lit || now ? 7.5f : 6.5f;
        box(SIDE, y - 2, WIDE - 2 * SIDE, 4, RAIL, 2);
        box(std::min(zero, here), y - 2, std::abs(here - zero), 4, FULL_, 0);
        box(zero - 1, y - 5, 2, 10, QUIET, 1);
        box(here - knob, y - knob, 2 * knob, 2 * knob, now ? FULL_ : KNOB, knob);
      } else {
        const std::string_view words = "Back to straight";
        const float wide = wideOf(words, TEXT) + 24;
        box((WIDE - wide) / 2, row.top + 6, wide, 28, lit ? Colour4{0.33f, 0.34f, 0.37f, 1} : Colour4{0.20f, 0.21f, 0.23f, 1}, 7);
        text((WIDE - wide) / 2 + 12, row.top + 25, words, WORDS);
      }
    }
  });
}

}  // namespace engine
