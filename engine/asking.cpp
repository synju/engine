#include "engine/asking.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace engine {

namespace {
// All before dense().
constexpr float MENU_WIDE = 132, ITEM = 32, MENU_HIGH = 2 * ITEM + 8, WIDE = 360, HIGH = 172, SIDE = 20, BUTTON = 84, INSIDE = 12;
constexpr float WAITS = 0.4f, AGAIN = 0.035f, BLINK = 0.53f;          // a held key: seconds until it does it again, and between those

/** The letter of a key on an English keyboard, 0 if it has none. */
char letterOf(Key key, bool shift) {
  struct Some { Key first; const char *plain, *shifted; };
  static constexpr std::array<Some, 7> ALL{{{Key::W, "wasdqe ", "WASDQE "}, {Key::F, "ftr", "FTR"}, {Key::B, "bcghijklmnopuvxyz", "BCGHIJKLMNOPUVXYZ"}, {Key::Zero, "0123456789", ")!@#$%^&*("}, {Key::Plus, "=", "+"}, {Key::Minus, "-", "_"}, {Key::Space, " ", " "}}};
  for (const Some& some : ALL) {
    const int k = static_cast<int>(key) - static_cast<int>(some.first);
    if (k >= 0 && k < static_cast<int>(std::char_traits<char>::length(some.plain))) return (shift ? some.shifted : some.plain)[k];
  }
  return 0;
}
}  // namespace

void Asking::open(const Input& input, const About& one) {
  now = Now::Menu; over = On::Nothing; about = one; name = one.name;
  const float dense = window.dense();
  left = std::clamp(input.pointerX / dense, 0.0f, std::max(static_cast<float>(window.width()) / dense - MENU_WIDE, 0.0f));
  top = std::clamp(input.pointerY / dense, 0.0f, std::max(static_cast<float>(window.height()) / dense - MENU_HIGH, 0.0f));
}

Asking::Place Asking::dialog() const {
  const float dense = window.dense();
  return {std::max((static_cast<float>(window.width()) / dense - WIDE) / 2, 0.0f), std::max((static_cast<float>(window.height()) / dense - HIGH) / 2, 0.0f), WIDE, HIGH};
}

Asking::Place Asking::place(On on) const {
  const Place all_ = dialog();
  switch (on) {
    case On::Rename: return {left + 4, top + 4, MENU_WIDE - 8, ITEM};
    case On::Delete: return {left + 4, top + 4 + ITEM, MENU_WIDE - 8, ITEM};
    case On::Field: return {all_.x + SIDE, all_.y + 58, WIDE - 2 * SIDE, 38};
    case On::Cancel: return {all_.x + WIDE - SIDE - 2 * BUTTON - 10, all_.y + HIGH - SIDE - 32, BUTTON, 32};
    case On::Good: return {all_.x + WIDE - SIDE - BUTTON, all_.y + HIGH - SIDE - 32, BUTTON, 32};
    case On::Nothing: break;
  }
  return {};
}

Asking::On Asking::under(const Input& input) const {
  const float x = input.pointerX / window.dense(), y = input.pointerY / window.dense();
  const auto on = [&](On one) { const Place p = place(one); return x >= p.x && x < p.x + p.w && y >= p.y && y < p.y + p.h; };
  if (now == Now::Menu) return on(On::Rename) ? On::Rename : on(On::Delete) ? On::Delete : On::Nothing;
  for (const On one : {On::Field, On::Cancel, On::Good}) if (on(one) && (one != On::Field || now == Now::Rename)) return one;
  return On::Nothing;
}

/** What the keys do to the name. True if any did something. */
bool Asking::type(const Input& input, float seconds) {
  const auto clear = [&] { name.clear(); caret = 0; all = false; };
  const auto act = [&](Key key) {
    if (input.held(Key::Control)) { if (key != Key::A) return false; all = !name.empty(); caret = name.size(); return true; }
    if (key == Key::Back || key == Key::Delete) {
      if (all) clear();
      else if (key == Key::Back && caret > 0) name.erase(--caret, 1);
      else if (key == Key::Delete && caret < name.size()) name.erase(caret, 1);
      return true;
    }
    if (key == Key::Left || key == Key::Home) { caret = key == Key::Home || all ? 0 : caret - std::min<std::size_t>(caret, 1); all = false; return true; }
    if (key == Key::Right || key == Key::End) { caret = key == Key::End || all ? name.size() : std::min(caret + 1, name.size()); all = false; return true; }
    const char letter = letterOf(key, input.held(Key::Shift) || input.pressed(Key::Shift));          // it may be up again already
    if (!letter || input.held(Key::Alt)) return false;
    if (all) clear();
    if (Pen::wideOf(name + letter) <= about.most) name.insert(caret++, 1, letter);
    return true;
  };
  bool did = false, held = false;
  for (int k = 0; k < static_cast<int>(Key::Count); k++) if (input.pressed(static_cast<Key>(k)) && act(static_cast<Key>(k))) { did = true; holding = 0; }
  // Only these go on while they are held: a letter seldom has to.
  for (const Key key : {Key::Back, Key::Delete, Key::Left, Key::Right}) if (input.held(key)) held = true;
  if (!held) { holding = 0; return did; }
  for (holding += seconds; holding >= WAITS + AGAIN; holding -= AGAIN)
    for (const Key key : {Key::Back, Key::Delete, Key::Left, Key::Right}) if (input.held(key)) did |= act(key);
  return did;
}

Asking::Answer Asking::update(const Input& input, float seconds) {
  Answer answer;
  if (now == Now::Shut) return answer;
  const On before = over;
  over = input.look || input.turn ? On::Nothing : under(input);
  answer.looks = over != before;
  if (input.pressed(Key::Escape)) { now = Now::Shut; answer.looks = true; return answer; }
  if (now == Now::Menu) {
    if (!input.press && !input.look) return answer;
    if (over == On::Delete && !about.deletes) return answer;
    answer.looks = true;
    now = over == On::Rename ? Now::Rename : over == On::Delete ? Now::Delete : Now::Shut;          // anywhere else puts it away
    over = On::Nothing; caret = name.size(); all = !name.empty(); blink = holding = 0;
    return answer;
  }
  if (now == Now::Rename) {
    const bool shown = blink < BLINK;
    blink = std::fmod(blink + seconds, 2 * BLINK);
    if (type(input, seconds)) { blink = 0; answer.looks = true; }
    answer.looks |= shown != (blink < BLINK);
  }
  if (input.press && over == On::Field) {
    const float x = input.pointerX / window.dense() - place(On::Field).x - INSIDE;
    const auto off = [&](std::size_t k) { return std::abs(Pen::wideOf(std::string_view(name).substr(0, k)) - x); };
    caret = 0;
    for (std::size_t k = 1; k <= name.size(); k++) if (off(k) < off(caret)) caret = k;
    all = false; blink = 0; answer.looks = true;
  }
  const bool good = input.pressed(Key::Enter) || (input.press && over == On::Good);
  if (good && now == Now::Delete) answer.away = true;
  else if (good) {
    const std::size_t from = name.find_first_not_of(' ');
    answer.name = from == std::string::npos ? "" : name.substr(from, name.find_last_not_of(' ') - from + 1);
  }
  if (good || (input.press && over == On::Cancel)) { now = Now::Shut; answer.looks = true; }
  return answer;
}

void Asking::draw(Frame& frame, Texture on) {
  if (now == Now::Shut) return;
  const float dense = window.dense(), across = static_cast<float>(window.width()) / dense, high = static_cast<float>(window.height()) / dense;
  constexpr Colour4 GROUND{0.11f, 0.115f, 0.125f, 1}, EDGE{0.27f, 0.28f, 0.31f, 1}, FIELD{0.06f, 0.063f, 0.07f, 1};
  pen.draw(frame, on, 0, 0, across, high, [&](const Pen::Page& page) {
    const auto framed = [&](const Place& p, const Colour4& edge, const Colour4& ground, float round) { page.box(p.x - 1, p.y - 1, p.w + 2, p.h + 2, edge, round + 1); page.box(p.x, p.y, p.w, p.h, ground, round); };
    if (now == Now::Menu) {
      framed({left, top, MENU_WIDE, MENU_HIGH}, EDGE, GROUND, 8);
      for (const On one : {On::Rename, On::Delete}) {
        const Place p = place(one);
        const bool can = one == On::Rename || about.deletes;
        if (over == one && can) page.box(p.x, p.y, p.w, p.h, Pen::CHOSEN, 6);
        page.text(p.x + 12, p.y + p.h / 2 + 5, one == On::Rename ? "Rename" : "Delete", can ? Pen::WORDS : Pen::PRESS_LIT);
      }
      return;
    }
    page.box(0, 0, across, high, {0, 0, 0, 0.5f}, 0);
    const Place p = dialog(), field = place(On::Field);
    framed(p, EDGE, GROUND, 12);
    page.text(p.x + SIDE, p.y + 36, (now == Now::Delete ? "Delete " : "Rename ") + about.kind, Pen::WORDS);
    if (now == Now::Delete) {
      page.text(p.x + SIDE, p.y + 72, name, Pen::WORDS);
      page.text(p.x + SIDE, p.y + 94, "It goes to the trash.", Pen::QUIET);
    } else {
      framed(field, Pen::BRIGHT, FIELD, 7);
      const float x = field.x + INSIDE, middle = field.y + field.h / 2;
      if (all) page.box(x - 2, middle - 11, Pen::wideOf(name) + 4, 22, {0.85f, 0.47f, 0.13f, 0.45f}, 3);
      page.text(x, middle + 5, name, Pen::WORDS);
      if (!all && blink < BLINK) page.box(x + Pen::wideOf(std::string_view(name).substr(0, caret)) - 0.5f, middle - 10, 1.5f, 20, Pen::WORDS, 0);
    }
    const auto button = [&](On which, std::string_view words, const Colour4& plain, const Colour4& lit) {
      const Place b = place(which);
      page.box(b.x, b.y, b.w, b.h, over == which ? lit : plain, 7);
      page.text(b.x + (b.w - Pen::wideOf(words)) / 2, b.y + b.h / 2 + 5, words, Pen::WORDS);
    };
    button(On::Cancel, "Cancel", Pen::PRESS, Pen::PRESS_LIT);
    if (now == Now::Delete) button(On::Good, "Delete", {0.66f, 0.16f, 0.13f, 1}, {0.80f, 0.22f, 0.18f, 1});
    else button(On::Good, "OK", {0.72f, 0.38f, 0.09f, 1}, Pen::BRIGHT);
  });
}

}  // namespace engine
