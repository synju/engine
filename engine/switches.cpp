#include "engine/switches.h"

#include <algorithm>
#include <cmath>

namespace engine {

namespace {
// All before dense().
constexpr float AWAY = 16, WIDE = 230, SIDE = 16, ROUND = 10, BELOW = 72;          // BELOW: kept free under it, for the button there
constexpr float HEADING = 40, NAME = 28, END = 8;
constexpr float RAIL_WIDE = 28, RAIL_HIGH = 16;

bool anyOn(std::span<const Switches::Switch> all, const std::string& group) { return std::any_of(all.begin(), all.end(), [&](const Switches::Switch& one) { return one.group == group && one.on; }); }
}  // namespace

float Switches::left() const { return static_cast<float>(window.width()) / window.dense() - AWAY - WIDE; }

std::vector<Switches::Row> Switches::rows(std::span<const Switch> all) {
  std::vector<Row> each;
  std::set<std::string> done;
  for (std::size_t k = 0; k < all.size(); k++) {
    if (!done.insert(all[k].group).second) continue;
    each.push_back({true, 0, HEADING, k});
    if (folded.contains(all[k].group)) continue;
    for (std::size_t j = k; j < all.size(); j++) if (all[j].group == all[k].group) each.push_back({false, 0, NAME, j});
  }
  many = each.size();
  // As many as fit; the wheel scrolls, as far as the last one.
  const float room = static_cast<float>(window.height()) / window.dense() - AWAY - BELOW - END;
  std::size_t last = each.size();
  for (float high = 0; last > 0 && high + each[last - 1].high <= room; last--) high += each[last - 1].high;
  first = std::min(first, std::min(last, many ? many - 1 : 0));
  std::vector<Row> seen; float top = 0;
  for (std::size_t k = first; k < each.size() && (seen.empty() || top + each[k].high <= room); k++) { seen.push_back(each[k]); seen.back().top = top; top += each[k].high; }
  return seen;
}

Switches::Answer Switches::update(const Input& input, std::span<Switch> all) {
  Answer answer;
  const float x = input.pointerX / window.dense() - left(), y = input.pointerY / window.dense() - AWAY;
  std::vector<Row> seen = rows(all);
  int now = -1;
  if (!input.turn && !input.look && x >= 0 && x < WIDE)
    for (std::size_t k = 0; k < seen.size(); k++) if (y >= seen[k].top && y < seen[k].top + seen[k].high) now = static_cast<int>(k);
  answer.looks = now != over;
  over = now;
  if (now < 0) { wheel = 0; return answer; }
  if (input.press) {
    const Row& row = seen[static_cast<std::size_t>(now)];
    const std::string group = all[row.which].group;
    answer.looks = true;
    if (!row.heading) { all[row.which].on = !all[row.which].on; answer.switched = true; }
    else if (x < WIDE - SIDE - RAIL_WIDE - 8) { if (!folded.erase(group)) folded.insert(group); }
    else { const bool on = !anyOn(all, group); for (Switch& one : all) if (one.group == group) one.on = on; answer.switched = true; }
  }
  wheel += input.wheel;
  for (; wheel >= 1; wheel--) if (first > 0) { first--; answer.looks = true; }
  for (; wheel <= -1; wheel++) { first++; answer.looks = true; }          // rows() stops it at the end
  return answer;
}

void Switches::draw(Frame& frame, Texture on, std::span<const Switch> all) {
  const std::vector<Row> seen = rows(all);
  if (seen.empty() || left() < 0) return;
  const float rowsHigh = seen.back().top + seen.back().high, high = rowsHigh + END;
  pen.draw(frame, on, left(), AWAY, WIDE, high, [&](const Pen::Page& page) {
    page.box(0, 0, WIDE, high, Pen::GROUND, ROUND);
    for (std::size_t k = 0; k < seen.size(); k++) {
      const Row& row = seen[k];
      const Switch& one = all[row.which];
      const bool lit = static_cast<int>(k) == over, now = row.heading ? anyOn(all, one.group) : one.on;
      const float middle = row.top + row.high / 2, rail = WIDE - SIDE - RAIL_WIDE;
      if (lit) page.box(6, row.top + 1, WIDE - 12, row.high - 2, Pen::HOVER, 6);
      if (row.heading) page.arrow(SIDE - 1, middle - 6, 12, Pen::WORDS, !folded.contains(one.group));
      page.text(SIDE + 20, middle + 5, row.heading ? one.group : one.name, row.heading || lit ? Pen::WORDS : Pen::QUIET);
      page.box(rail, middle - RAIL_HIGH / 2, RAIL_WIDE, RAIL_HIGH, now ? Pen::BRIGHT : Pen::RAIL, RAIL_HIGH / 2);
      page.box(now ? rail + RAIL_WIDE - RAIL_HIGH + 2 : rail + 2, middle - RAIL_HIGH / 2 + 2, RAIL_HIGH - 4, RAIL_HIGH - 4, now ? Pen::KNOB : Pen::QUIET, RAIL_HIGH / 2 - 2);
    }
    // Where one is, if there is more than what is seen.
    const auto of = static_cast<float>(many);
    if (seen.size() < many) page.box(WIDE - 6, rowsHigh * static_cast<float>(first) / of, 3, rowsHigh * static_cast<float>(seen.size()) / of, Pen::QUIET, 1.5f);
  });
}

}  // namespace engine
