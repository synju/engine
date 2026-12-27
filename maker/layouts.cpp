#include "layouts.h"

#include <limits>

namespace maker {
namespace {

using Names = std::vector<std::string>;

Area area(std::string job, double x0, double y0, double x1, double y1, std::optional<Box> gap = {}) { return {std::move(job), {x0, y0, x1, y1}, gap, {}, 0, 0}; }
Doorway through(double x, double y, int along) { Doorway d; d.at = {x, y}; d.along = along; return d; }

/** Every layout is made in one corner of a sheet, always the same way round. much: larger or smaller small rooms. */
struct Sheet {
  Dice& dice;
  double wide, deep, much;
  Layout out{};

  double uniform(double a, double b) { return dice.uniform(a, b); }

  void lShape() {
    wide += uniform(0.4, 1.3) * much;
    deep += uniform(0.5, 1.2) * much;
    const double a = std::min(uniform(0.36, 0.56) * wide, wide - 2.0), b = std::min(uniform(0.36, 0.52) * deep, deep - 2.0);
    out.areas = {area("main", 0, 0, wide, deep, Box{wide - a, deep - b, wide, deep})};
  }

  void twoRooms() {
    const std::string job = dice.choice({"store", "store", "office", "kitchen", "bathroom"});
    double w = uniform(2.4, 3.5) * much, d = std::max(uniform(0.6, 1.1) * deep, 2.3);
    if (job == "bathroom") { w = uniform(1.25, 1.6); d = uniform(1.95, 2.4); }
    if (deep - d < 0.5) d = deep;
    const double x = wide + GAP;
    out.areas = {area("main", 0, 0, wide, deep), area(job, x, 0, x + w, d)};
    out.doorways = {through(wide + GAP / 2, uniform(0.75, d - 0.75), 0)};
    if (d < deep) out.voids = {{wide, d, x + w, deep}};
  }

  void sideRooms() {
    deep = std::max(deep, 4.4);
    const double w = uniform(2.2, 3.0) * much, d = uniform(0.43, 0.57) * (deep - GAP), x = wide + GAP;
    const auto jobs = dice.sample(Names{"store", "office", "kitchen"}, 2);
    out.areas = {area("main", 0, 0, wide, deep), area(jobs[0], x, 0, x + w, d), area(jobs[1], x, d + GAP, x + w, deep)};
    out.doorways.push_back(through(wide + GAP / 2, uniform(0.72, d - 0.72), 0));
    out.doorways.push_back(through(wide + GAP / 2, uniform(d + GAP + 0.72, deep - 0.72), 0));
  }

  void corridor() {
    wide = std::min(wide, 5.5); deep = std::min(deep, 4.5);
    const double high = uniform(1.4, 1.75), end = wide + GAP + uniform(2.1, 2.8) * much, y = high + GAP;
    const auto jobs = dice.sample(Names{"store", "office", "kitchen"}, 2);
    out.areas = {area("main", 0, y, wide, y + deep), area(jobs[0], wide + GAP, y, end, y + deep), area("corridor", 0, 0, end, high)};
    out.doorways.push_back(through(uniform(0.75, wide - 0.75), high + GAP / 2, 1));
    out.doorways.push_back(through(uniform(wide + GAP + 0.72, end - 0.72), high + GAP / 2, 1));
    if (dice.random() < 0.55) {                   // a room on the other side too
      const double w = std::min(uniform(2.6, 3.8) * much, end - 1.2), d = uniform(2.2, 2.8), x = dice.choice({0.0, end - w});
      out.areas.push_back(area(jobs[1], x, -GAP - d, x + w, -GAP));
      out.doorways.push_back(through(uniform(x + 0.72, x + w - 0.72), -GAP / 2, 1));
      out.voids = {x == 0 ? Box{w, -GAP - d, end, 0} : Box{0, -GAP - d, end - w, 0}};
    }
  }

  void divided() {
    wide += uniform(0.6, 1.6) * much;
    deep = std::max(deep, 4.5) + uniform(0, 0.7) * much;
    std::optional<Box> gap;
    if (dice.random() < 0.45) {
      const double a = uniform(1.0, 1.7), b = uniform(0.9, 1.5);
      gap = Box{wide - a, deep - b, wide, deep};
    }
    const int side = dice.range(2), many = wide > 5.6 ? dice.choice({1, 2}) : 1;
    for (int n = 0; n < many; n++) {
      double x = wide * (many == 2 ? (n ? 0.68 : 0.36) : uniform(0.4, 0.6));
      x += uniform(-0.25, 0.25);
      const double reach = uniform(0.34, 0.55) * deep;
      if (gap) x = std::min(x, (*gap)[0] - 1.1);  // the corner is at the top right: stay clear of it
      if (!out.stubs.empty() && x - out.stubs.back()[2] < 1.2) continue;
      const bool low = n == 0 ? side : 1 - side;  // from the one wall, then from the other
      out.stubs.push_back(low ? Box{x - GAP / 2, 0, x + GAP / 2, reach} : Box{x - GAP / 2, deep - reach, x + GAP / 2, deep});
    }
    const double thick = uniform(0.16, 0.34);
    for (int k = 0; k < 60; k++) {
      if (out.pillars.size() >= 2 || (!out.pillars.empty() && dice.random() < 0.02)) break;
      const double x = uniform(1.0, wide - 1.0), y = uniform(1.0, deep - 1.0);
      const auto clear = [&](const Box& b) { return std::max({b[0] - x, x - b[2], b[1] - y, y - b[3]}) > 0.95; };
      if (std::all_of(out.stubs.begin(), out.stubs.end(), clear) && (!gap || clear(*gap))
          && std::all_of(out.pillars.begin(), out.pillars.end(), [&](const Triple& p) { return clear({p[0], p[1], p[0], p[1]}); })) out.pillars.push_back({x, y, thick});
    }
    out.areas = {area("main", 0, 0, wide, deep, gap)};
  }

  /** A kitchen and a bathroom next to each other, both off the main room. */
  void kitchenSide() {
    deep = std::max(deep, 4.6);
    const double bw = uniform(1.25, 1.55), bd = uniform(1.95, 2.3), kw = uniform(2.2, 3.0) * much, x = wide + GAP, top = deep - bd - GAP;
    std::optional<Box> gap;
    if (dice.random() < 0.35) {                   // a corner missing on the far side
      const double a = uniform(0.3, 0.45) * wide, b = uniform(0.3, 0.45) * deep;
      gap = Box{0, deep - b, a, deep};
    }
    out.areas = {area("main", 0, 0, wide, deep, gap), area("kitchen", x, 0, x + kw, top), area("bathroom", x, deep - bd, x + bw, deep)};
    out.doorways.push_back(through(wide + GAP / 2, uniform(0.75, top - 0.75), 0));
    out.doorways.push_back(through(wide + GAP / 2, uniform(deep - bd + 0.72, deep - 0.72), 0));
    out.voids = {{x + bw, top, x + kw, deep}};
  }

  /** Rooms next to each other from x on. The bathroom is small, the others share what is left. */
  std::vector<Area> row(const Names& jobs, double x, double y, double end, double high) {
    const double small = uniform(1.3, 1.6), bath = std::count(jobs.begin(), jobs.end(), "bathroom") ? small : 0.0;
    const double left = end - GAP * static_cast<double>(jobs.size() - 1) - bath;
    std::vector<double> others;
    for (const auto& job : jobs) if (job != "bathroom") others.push_back(uniform(0.85, 1.15));
    const double all = sum(others, [](double n) { return n; });
    std::vector<Area> rooms;
    std::size_t next = 0;
    for (const auto& job : jobs) {
      const double to = x + (job == "bathroom" ? small : left * others[next++] / all);
      rooms.push_back(area(job, x, y, to, y + high));
      x = to + GAP;
    }
    return rooms;
  }

  /** Three small rooms side by side, behind the main one. */
  void backRooms() {
    wide = std::max(wide, 5.75);
    const double d = uniform(2.1, 2.7);
    const auto jobs = dice.choice({Names{"bathroom", "kitchen", "office"}, Names{"bathroom", "kitchen", "store"}, Names{"kitchen", "bathroom", "office"}, Names{"office", "kitchen", "bathroom"}});
    const auto rooms = row(jobs, 0, deep + GAP, wide, d);
    out.areas = {area("main", 0, 0, wide, deep)};
    append(out.areas, rooms);
    for (const auto& r : rooms) out.doorways.push_back(through(uniform(r.box[0] + 0.66, r.box[2] - 0.66), deep + GAP / 2, 1));
  }

  /** A short hall beside the main room, with small rooms on both sides of it. */
  void hall() {
    const double end = uniform(4.2, 5.0) * much, high = uniform(1.3, 1.55), low = uniform(2.4, 3.0), up = uniform(2.1, 2.6);
    const double y = low + GAP, top = y + high + GAP, all = std::max(top + up, deep);
    double start = uniform(std::max(0.0, y + high + 0.1 - deep), std::min(all - deep, y - 0.1));      // of the main room: the hall comes out in it
    start = start < 0.5 ? 0 : all - deep - start < 0.5 ? all - deep : start;
    const double x = wide + GAP;
    Names jobs{"kitchen", "bathroom"};
    dice.shuffle(jobs);
    const auto above = row(jobs, x, top, end, all - top);
    const auto below = area(dice.choice({"office", "office", "store"}), x, 0, x + end, low);
    out.doorways = {through(wide + GAP / 2, y + high / 2, 0)};
    out.doorways.push_back(through(uniform(x + 0.72, x + end - 0.72), y - GAP / 2, 1));
    for (const auto& r : above) out.doorways.push_back(through(uniform(r.box[0] + 0.66, r.box[2] - 0.66), top - GAP / 2, 1));
    if (start > 0.01) out.voids.push_back({0, 0, wide, start});
    if (all - start - deep > 0.01) out.voids.push_back({0, start + deep, wide, all});
    out.areas = {area("main", 0, start, wide, start + deep), area("corridor", x, y, x + end, y + high), below};
    append(out.areas, above);
  }

  /** A long hall: the main room and an office on one side, kitchen and bathroom on the other. */
  void hallway() {
    wide = std::min(wide, 5.5); deep = std::min(deep, 4.5);
    const double high = uniform(1.35, 1.7), end = wide + GAP + uniform(2.3, 3.0) * much, y = high + GAP;
    const double w = uniform(4.2, 4.9), d = uniform(2.1, 2.6), x = dice.choice({0.0, end - w});
    Names jobs{"kitchen", "bathroom"};
    dice.shuffle(jobs);
    const auto below = row(jobs, x, -GAP - d, w, d);
    const std::string beside = dice.choice({"office", "office", "store"});
    out.areas = {area("main", 0, y, wide, y + deep), area(beside, wide + GAP, y, end, y + deep), area("corridor", 0, 0, end, high)};
    append(out.areas, below);
    out.doorways.push_back(through(uniform(0.75, wide - 0.75), high + GAP / 2, 1));
    out.doorways.push_back(through(uniform(wide + GAP + 0.72, end - 0.72), high + GAP / 2, 1));
    for (const auto& r : below) out.doorways.push_back(through(uniform(r.box[0] + 0.66, r.box[2] - 0.66), -GAP / 2, 1));
    out.voids = {x == 0 ? Box{w, -GAP - d, end, 0} : Box{0, -GAP - d, end - w, 0}};
  }
};

}  // namespace

std::vector<Box> around(const Box& box, const std::vector<Box>& gaps) {
  const auto [x0, y0, x1, y1] = box;
  std::vector<double> xs{x0, x1};
  for (const auto& g : gaps) for (const double x : {g[0], g[2]}) if (x0 < x && x < x1) xs.push_back(x);
  xs = sortedSet(xs);
  std::vector<Box> left;
  struct Strip { Spot span; double start; };
  std::vector<Strip> open;                        // strips that may go on in the next column
  for (std::size_t n = 0; n + 1 < xs.size(); n++) {
    const double a = xs[n], b = xs[n + 1];
    std::vector<Spot> cuts, spans;
    for (const auto& g : gaps) if (g[0] < (a + b) / 2 && (a + b) / 2 < g[2]) cuts.push_back({g[1], g[3]});
    double y = y0;
    for (const auto& [low, high] : sorted(cuts)) {
      if (low > y + 1e-9) spans.push_back({y, std::min(low, y1)});
      y = std::max(y, high);
    }
    if (y < y1 - 1e-9) spans.push_back({y, y1});
    for (const auto& s : open) if (std::find(spans.begin(), spans.end(), s.span) == spans.end()) left.push_back({s.start, s.span[0], a, s.span[1]});
    std::vector<Strip> next;
    for (const auto& span : spans) {
      if (span[1] - span[0] <= 1e-9) continue;
      const auto old = std::find_if(open.begin(), open.end(), [&](const Strip& s) { return s.span == span; });
      const double start = old == open.end() ? a : old->start;
      if (std::none_of(next.begin(), next.end(), [&](const Strip& s) { return s.span == span; })) next.push_back({span, start});
    }
    open = std::move(next);
  }
  for (const auto& s : open) left.push_back({s.start, s.span[0], x1, s.span[1]});
  return left;
}

std::vector<Box> roomsOf(const Area& one) { return around(one.box, one.gap ? std::vector<Box>{*one.gap} : std::vector<Box>{}); }

Outline outline(const std::vector<Box>& boxes, double out) {
  std::vector<Box> grown;
  for (const auto& b : boxes) grown.push_back({b[0] - out, b[1] - out, b[2] + out, b[3] + out});
  std::array<std::vector<double>, 2> lines;
  for (std::size_t n = 0; n < 2; n++) {
    for (const auto& g : grown) for (const std::size_t k : {n, n + 2}) lines[n].push_back(rounded(g[k], 5));
    lines[n] = sortedSet(lines[n]);
  }
  const auto& [xs, ys] = lines;
  const Box all{xs.front(), ys.front(), xs.back(), ys.back()};
  const auto inside = [&](const Spot& p) {
    return std::any_of(grown.begin(), grown.end(), [&](const Box& g) { return g[0] < p[0] && p[0] < g[2] && g[1] < p[1] && p[1] < g[3]; });
  };
  constexpr double TINY = 1e-4;
  Outline made;
  for (int side = 0; side < 4; side++) {
    const bool flat = side % 2 == 0;
    const auto &across = flat ? ys : xs, &spans = flat ? xs : ys;
    const int way = side < 2 ? 1 : -1;
    const auto at = [&](double line, double along, double off) { return flat ? Spot{along, line + off * way} : Spot{line + off * way, along}; };
    for (const double line : across) {
      std::optional<double> start;
      for (std::size_t n = 0; n < spans.size(); n++) {
        const double a = spans[n], b = n + 1 < spans.size() ? spans[n + 1] : spans[n] + 1, middle = (a + b) / 2;
        const bool edge = inside(at(line, middle, -TINY)) && !inside(at(line, middle, TINY));
        if (edge && !start) start = a;
        else if (!edge && start) {
          made.edges.push_back({side, line, *start, a, inside(at(line, *start - TINY, TINY)), inside(at(line, a + TINY, TINY))});
          start.reset();
        }
      }
    }
  }
  made.parts = around(all, around(all, grown));
  return made;
}

Layout drawLayout(Dice& dice, const std::string& kind, double wide, double deep, const std::string& size) {
  Sheet sheet{dice, wide, deep, size == "small" ? 0.88 : size == "large" ? 1.12 : 1.0};
  if (kind == "box") sheet.out.areas = {area("main", 0, 0, wide, deep)};
  else if (kind == "l-shape") sheet.lShape();
  else if (kind == "two-rooms") sheet.twoRooms();
  else if (kind == "side-rooms") sheet.sideRooms();
  else if (kind == "corridor") sheet.corridor();
  else if (kind == "divided") sheet.divided();
  else if (kind == "kitchen-side") sheet.kitchenSide();
  else if (kind == "back-rooms") sheet.backRooms();
  else if (kind == "hall") sheet.hall();
  else if (kind == "hallway") sheet.hallway();
  else throw std::runtime_error("no such layout: " + kind);

  // Then it is turned and mirrored.
  Layout out = std::move(sheet.out);
  out.kind = kind;
  Spot middle{}, whole_{};
  for (std::size_t n = 0; n < 2; n++) {
    double a = out.areas[0].box[n], b = out.areas[0].box[n + 2];
    for (const auto& one : out.areas) { a = std::min(a, one.box[n]); b = std::max(b, one.box[n + 2]); }
    middle[n] = (a + b) / 2; whole_[n] = b - a;
  }
  std::array<int, 2> flip{};
  for (int& f : flip) f = dice.choice({-1, 1});
  const bool swap = dice.random() < 0.5;
  const auto spot = [&](double x, double y) -> Spot {
    x = (x - middle[0]) * flip[0]; y = (y - middle[1]) * flip[1];
    return swap ? Spot{y, x} : Spot{x, y};
  };
  const auto turned = [&](const Box& b) -> Box {
    const Spot p = spot(b[0], b[1]), q = spot(b[2], b[3]);
    return {std::min(p[0], q[0]), std::min(p[1], q[1]), std::max(p[0], q[0]), std::max(p[1], q[1])};
  };
  for (auto& a : out.areas) { a.box = turned(a.box); if (a.gap) a.gap = turned(*a.gap); }
  for (auto& d : out.doorways) { d.at = spot(d.at[0], d.at[1]); if (swap) d.along = 1 - d.along; }
  for (auto& v : out.voids) v = turned(v);
  for (auto& s : out.stubs) s = turned(s);
  for (auto& p : out.pillars) { const Spot at = spot(p[0], p[1]); p = {at[0], at[1], p[2]}; }
  out.wide = whole_[swap]; out.deep = whole_[!swap];
  return out;
}

}  // namespace maker
