#include "engine/panel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace engine {

namespace {
// All before dense().
constexpr float AWAY = 16, WIDE = 280, SIDE = 16, ROUND = 10;
constexpr float HEADING = 42, SLIDE = 50, LEVEL = 44, NAME = 32, END = 8, TRACK = 35;          // TRACK: how far down its row a slider is


constexpr std::size_t MOST = 8;                   // names shown at once, the wheel scrolls
}  // namespace

std::vector<Panel::Row> Panel::rows(std::span<const Slider> sliders, const List& list) {
  std::vector<Row> all; float top = 0;
  const auto add = [&](Kind kind, float high, std::size_t which, const std::string& group) { all.push_back({kind, top, high, which, group}); top += high; };
  std::set<std::string> done;
  for (std::size_t k = 0; k < sliders.size(); k++) {
    if (!done.insert(sliders[k].group).second) continue;
    const std::string& group = sliders[k].group;
    add(Kind::Heading, HEADING, k, group);
    if (folded.contains(group)) continue;
    for (std::size_t j = k; j < sliders.size(); j++) if (sliders[j].group == group) add(Kind::Slide, SLIDE, j, group);
    add(Kind::Level, LEVEL, k, group);
  }
  if (!list.names.empty()) {
    add(Kind::Heading, HEADING, 0, list.heading);
    if (!folded.contains(list.heading)) {
      const float room = static_cast<float>(window.height()) / window.dense() - 2 * AWAY - top - END;          // as many as fit
      const std::size_t shown = std::min({list.names.size(), MOST, static_cast<std::size_t>(std::max(room / NAME, 1.0f))});
      first = std::min(first, list.names.size() - shown);
      for (std::size_t k = first; k < first + shown; k++) add(Kind::Name, NAME, k, list.heading);
      add(Kind::End, END, 0, list.heading);
    }
  }
  return all;
}

Panel::Answer Panel::update(const Input& input, std::span<const Slider> sliders, const List& list, float seconds) {
  Answer answer;
  const float x = input.pointerX / window.dense() - AWAY, y = input.pointerY / window.dense() - AWAY;
  const std::vector<Row> all = rows(sliders, list);
  if (!input.grab || held >= static_cast<int>(sliders.size())) { answer.looks |= held >= 0; held = -1; }
  // The pointer is hidden while the right button is held, so a menu can only come when it is let go.
  if (input.look && !looked) meant = over >= 0 && over < static_cast<int>(all.size()) && all[static_cast<std::size_t>(over)].kind == Kind::Name ? std::optional(all[static_cast<std::size_t>(over)].which) : std::nullopt;
  else if (!input.look && looked) { answer.meant = meant; meant.reset(); }
  looked = input.look;
  int now = -1;
  if (held < 0 && !input.turn && !input.look && x >= 0 && x < WIDE)
    for (std::size_t k = 0; k < all.size(); k++) if (y >= all[k].top && y < all[k].top + all[k].high) now = static_cast<int>(k);
  if (held < 0) { answer.looks |= now != over; over = now; }
  if (now >= 0 && input.press) {
    const Row& row = all[static_cast<std::size_t>(now)];
    const std::string& group = row.group;
    answer.looks = true;
    if (row.kind == Kind::Heading) { if (!folded.erase(group)) folded.insert(group); }
    else if (row.kind == Kind::Slide) held = static_cast<int>(row.which);
    else if (row.kind == Kind::Name) { pressed = row.which; pressedAt = y; grabbed = y - row.top; dragging = false; }
    else if (row.kind == Kind::Level) for (const Slider& one : sliders) if (one.group == group && *one.by != 0) { *one.by = 0; answer.moved = true; }
  }
  // A name is picked when the button is let go, unless it was dragged to another place. The dragged one has the place it covers most
  // of, and the others make room for it at once: it always lands where it is seen.
  if (places.size() != list.names.size()) {
    places.resize(list.names.size());
    for (std::size_t k = 0; k < places.size(); k++) places[k] = NAME * static_cast<float>(k);
    pressed.reset(); dragging = false; answer.looks = true;
  }
  const auto top = std::find_if(all.begin(), all.end(), [](const Row& one) { return one.kind == Kind::Name; });
  if (top == all.end()) { pressed.reset(); dragging = false; }
  if (pressed) {
    dragging |= std::abs(y - pressedAt) > 4;
    if (dragging) {
      const float at = std::clamp(y - grabbed - top->top + NAME * static_cast<float>(first), 0.0f, NAME * static_cast<float>(places.size() - 1));
      answer.looks |= at != places[*pressed];
      places[*pressed] = at; to = static_cast<std::size_t>(std::lround(at / NAME));
    }
    if (!input.grab) {
      if (!dragging) answer.picked = pressed;
      else if (to != *pressed) {
        answer.from = pressed; answer.to = to;
        const float at = places[*pressed];
        places.erase(places.begin() + static_cast<std::ptrdiff_t>(*pressed)); places.insert(places.begin() + static_cast<std::ptrdiff_t>(to), at);
      }
      pressed.reset(); dragging = false; answer.looks = true;
    }
  }
  for (std::size_t k = 0; k < places.size(); k++) {
    std::size_t place = k;
    if (dragging) { if (k == *pressed) continue; if (k > *pressed) place--; if (place >= to) place++; }
    const float there = NAME * static_cast<float>(place), off = places[k] - there;
    if (off == 0) continue;
    places[k] = std::abs(off) < 0.3f ? there : there + off * std::exp(-std::min(seconds, 0.02f) * 22);
    answer.looks = true;
  }
  if (now >= 0 && all[static_cast<std::size_t>(now)].kind == Kind::Name) {          // the wheel scrolls the list
    wheel += input.wheel;
    for (; wheel >= 1; wheel--) if (first > 0) { first--; answer.looks = true; }
    for (; wheel <= -1; wheel++) { first++; answer.looks = true; }                    // rows() stops it at the end
  } else wheel = 0;
  if (held >= 0) {
    const Slider& one = sliders[static_cast<std::size_t>(held)];
    float by = one.least + std::clamp((x - SIDE) / (WIDE - 2 * SIDE), 0.0f, 1.0f) * (one.most - one.least);
    if (std::abs(by) < (one.most - one.least) * 0.012f) by = 0;             // easy to put back straight
    if (by != *one.by) { *one.by = by; answer.moved = answer.looks = true; }
  }
  return answer;
}

void Panel::draw(Frame& frame, Texture on, std::span<const Slider> sliders, const List& list) {
  const std::vector<Row> all = rows(sliders, list);
  if (all.empty()) return;
  const float high = all.back().top + all.back().high;
  pen.draw(frame, on, AWAY, AWAY, WIDE, high, [&](const Pen::Page& page) {
    page.box(0, 0, WIDE, high, Pen::GROUND, ROUND);
    for (std::size_t k = 0; k < all.size(); k++) {
      const Row& row = all[k];
      const bool lit = static_cast<int>(k) == over;
      if (row.kind == Kind::Heading) {
        if (lit) page.box(4, row.top + 4, WIDE - 8, row.high - 8, Pen::HOVER, ROUND - 4);
        const float middle = row.top + row.high / 2;
        page.arrow(SIDE - 1, middle - 6, 12, Pen::WORDS, !folded.contains(row.group));
        page.text(SIDE + 20, middle + 5, row.group, Pen::WORDS);
      } else if (row.kind == Kind::Slide) {
        const Slider& one = sliders[row.which];
        const bool now = held == static_cast<int>(row.which);
        page.text(SIDE, row.top + 18, one.name, lit || now ? Pen::WORDS : Pen::QUIET);
        char number[16]; std::snprintf(number, sizeof number, "%.0f\x7f", static_cast<double>(std::round(*one.by) + 0.0f));
        page.text(WIDE - SIDE - Pen::wideOf(number), row.top + 18, number, Pen::WORDS);
        const auto place = [&](float by) { return SIDE + std::clamp((by - one.least) / std::max(one.most - one.least, 1e-3f), 0.0f, 1.0f) * (WIDE - 2 * SIDE); };
        const float y = row.top + TRACK, zero = place(0), here = place(*one.by), knob = lit || now ? 7.5f : 6.5f;
        page.box(SIDE, y - 2, WIDE - 2 * SIDE, 4, Pen::RAIL, 2);
        page.box(std::min(zero, here), y - 2, std::abs(here - zero), 4, Pen::BRIGHT, 0);
        page.box(zero - 1, y - 5, 2, 10, Pen::QUIET, 1);
        page.box(here - knob, y - knob, 2 * knob, 2 * knob, now ? Pen::BRIGHT : Pen::KNOB, knob);
      } else if (row.kind == Kind::Level) {
        const std::string_view words = "Back to straight";
        const float wide = Pen::wideOf(words) + 24;
        page.box((WIDE - wide) / 2, row.top + 6, wide, 28, lit ? Pen::PRESS_LIT : Pen::PRESS, 7);
        page.text((WIDE - wide) / 2 + 12, row.top + 25, words, Pen::WORDS);
      }
    }
    // The names, wherever they are just now; the dragged one last, on top of the others.
    const auto name = [&](std::size_t k, float at, bool lit) {
      const bool now = k == list.chosen, up = dragging && k == *pressed;
      if (up) page.box(8, at + 2, WIDE - 16, NAME - 4, Pen::PRESS_LIT, 6);
      if (now || lit) page.box(8, at + 2, WIDE - 16, NAME - 4, now ? Pen::CHOSEN : Pen::HOVER, 6);
      if (now) page.box(SIDE, at + NAME / 2 - 4, 8, 8, Pen::BRIGHT, 4);
      page.text(SIDE + 20, at + NAME / 2 + 5, list.names[k], now || lit || up ? Pen::WORDS : Pen::QUIET);
    };
    const auto top = std::find_if(all.begin(), all.end(), [](const Row& one) { return one.kind == Kind::Name; });
    if (top != all.end() && places.size() == list.names.size()) {
      const float under = all.back().top;
      for (std::size_t k = 0; k <= places.size(); k++) {
        if (dragging ? k == *pressed : k == places.size()) continue;
        const std::size_t one = k == places.size() ? *pressed : k;
        const float at = top->top + places[one] - NAME * static_cast<float>(first);
        if (at < top->top - 1 || at + NAME > under + 1) continue;          // scrolled out of sight
        name(one, at, !dragging && over >= 0 && over < static_cast<int>(all.size()) && all[static_cast<std::size_t>(over)].kind == Kind::Name && all[static_cast<std::size_t>(over)].which == one);
      }
    }
    // Where one is in a list that is longer than what is shown.
    const auto from = std::find_if(all.begin(), all.end(), [](const Row& one) { return one.kind == Kind::Name; });
    const auto shown = static_cast<float>(std::count_if(all.begin(), all.end(), [](const Row& one) { return one.kind == Kind::Name; })), of = static_cast<float>(list.names.size());
    if (shown > 0 && shown < of) page.box(WIDE - 6, from->top + shown * NAME * static_cast<float>(first) / of, 3, shown * NAME * shown / of, Pen::QUIET, 1.5f);
  });
}

}  // namespace engine
