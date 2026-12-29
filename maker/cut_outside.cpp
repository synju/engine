// The building from outside: its outer walls, roof, gutters, chimney and shutters, and the ground around it. As outside.py draws them.
#include <algorithm>
#include <cmath>

#include "cut.h"
#include "layouts.h"
#include "roofs.h"

namespace maker {
namespace {

constexpr double SKIN = 0.10, FACE = 0.22;        // how thick the outer layer of a wall is, and how far its face is from that of the room
constexpr int LONGEST = -1;
const Cut::More FLOW{{}, true, LONGEST};
Cut::More turnedBy(double x, double y, double z, bool flow = false) { return {{x, y, z}, flow, LONGEST}; }

template <class... Rest> Triple shade(int v, const Rest&... all) { const std::array<Triple, sizeof...(Rest)> each = {all...}; return each[static_cast<std::size_t>(v)]; }

Recipe concrete(double value = 1.0) { return scan({"concrete_wall_008", 2.7}, {{"saturation", 0.25}, {"value", value}, {"family", "lintel"}}); }
Recipe clayTiles() { return scan({"red_plaster_weathered", 2.0}, {{"family", "roof clay"}}); }
Recipe sheetIron() { return scan({"corrugated_iron_02", 2.7}, {{"value", 1.6}, {"metal", 0.6}, {"family", "outer sheet"}}); }

Recipe facadeOf(int v) {
  switch (v) {
    case 0: return scan({"factory_brick", 1.2}, {{"family", "facade"}});
    case 1: return scan({"red_brick_03", 1.0}, {{"family", "facade"}});
    case 2: return scan({"painted_brick", 1.8}, {{"saturation", 0.06}, {"value", 1.05}, {"family", "facade"}});
    case 3: return scan({"painted_plaster_wall", 2.0}, {{"value", 1.5}, {"saturation", 0.5}, {"family", "facade"}});
    case 4: return scan({"painted_plaster_wall", 2.0}, {{"tint", Triple{0.95, 0.84, 0.66}}, {"value", 1.15}, {"family", "facade"}});
    case 5: return scan({"concrete_brick_wall_001", 1.5}, {{"family", "facade"}});
    case 6: return sheetIron();
    case 7: return scan({"weathered_planks", 1.6}, {{"value", 1.2}, {"family", "outer boards"}});
    default: return scan({"brick_wall_001", 1.1}, {{"family", "facade"}});
  }
}

Recipe groundOf(int v) {
  switch (v) {
    case 0: return scan({"hangar_concrete_floor", 2.6}, {{"family", "hard ground"}, {"value", 1.5}});
    case 1: return scan({"concrete_wall_008", 2.7}, {{"family", "hard ground"}, {"saturation", 0.2}, {"value", 1.1}});
    case 2: return scan({"concrete_floor_worn_001", 3.4}, {{"family", "hard ground"}, {"value", 1.6}});
    case 3: return scan({"yard_gravel", 1.6}, {{"family", "gravel"}});
    case 4: return scan({"yard_dirt", 2.6}, {{"family", "dirt"}});
    case 5: return scan({"yard_slabs", 2.0}, {{"family", "slabs"}});
    case 6: return scan({"yard_paving", 1.6}, {{"family", "paving"}});
    case 7: return scan({"yard_asphalt", 2.0}, {{"family", "asphalt"}});
    case 8: return scan({"yard_grass", 1.2}, {{"family", "lawn"}});
    default: return scan({"yard_soil", 1.4}, {{"family", "soil"}});
  }
}

/** The parts of a stretch that lie on one plane each. */
std::vector<Spot> halves(const RoofShape& s, double y0, double y1) {
  const double middle = (s.low + s.high) / 2;
  if (s.kind == Roofing::Gable && y0 < middle - 1e-6 && y1 > middle + 1e-6) return {{y0, middle}, {middle, y1}};
  return {{y0, y1}};
}
/** Degrees and length of a line that goes from one place to the other. */
Spot slant(double y0, double z0, double y1, double z1) { return {degrees(std::atan2(z1 - z0, y1 - y0)), hypot(y1 - y0, z1 - z0)}; }

/** A board on the slope of a roof, its underside so far above that of the roof. extra: degrees its lower edge stands up more, as tiles do. */
void tilted(Cut& m, const RoofShape& shape, double x, double wide, double y0, double y1, double lift, double thick, const Recipe& material, double extra = 0.0, bool flow = false) {
  const double z0 = rise(shape, y0), z1 = rise(shape, y1);
  const auto [turn, long_] = slant(y0, z0, y1, z1);
  const double a = radians(turn), out = lift + thick / 2;
  m.box({wide, long_, thick}, {x, (y0 + y1) / 2 - std::sin(a) * out, (z0 + z1) / 2 + std::cos(a) * out - thick / 2}, material, 0,
    turnedBy(extra != 0 ? turn - std::copysign(extra, turn) : turn, 0, 0, flow));
}

struct Rim { int side; double line, a, b; bool moreA, moreB; };
std::vector<Rim> rims(const Sizes& s) {
  std::vector<Rim> out;
  for (const auto& [side, line, a, b, moreA, moreB] : s.rows<6>("edges")) out.push_back({static_cast<int>(side), line, a, b, moreA != 0, moreB != 0});
  return out;
}

void flatRoof(Cut& m, int v, const std::vector<Box>& parts, const std::vector<Rim>& edges, const Recipe& trim, double edge) {
  const Recipe top = v == 0 ? plain({"roof felt", Triple{0.045, 0.046, 0.05}, 0.95}, {{"bump", 1.0}, {"grain", 220}}) : scan({"dirty_concrete", 1.1}, {{"value", 1.2}, {"family", "roof gravel"}});
  for (const auto& [a, b, c, d] : parts) m.box({c - a, d - b, 0.15}, {(a + c) / 2, (b + d) / 2, 0}, top, 0, FLOW);
  for (const auto& one : edges) {
    const int way = one.side < 2 ? 1 : -1;
    const bool level = one.side % 2 == 0;
    const double a = one.a - edge * (!one.moreA && level), b = one.b + edge * (!one.moreB && level);
    for (const auto& [thick, low, high] : {Triple{edge, -0.015, 0.235}, Triple{0.07, 0.235, 0.25}}) {      // a rim, and the metal on top
      const double off = one.line + way * (edge - thick / 2);
      m.box(level ? Triple{b - a, thick, high - low} : Triple{thick, b - a, high - low}, level ? Triple{(a + b) / 2, off, low} : Triple{off, (a + b) / 2, low}, trim, 0);
    }
  }
}

}  // namespace

void cutOuterWall(Cut& m, int v, const Sizes& s) {
  const double width = s.number("width", 3.0), height = s.number("height", 3.0), middle = FACE - SKIN / 2;
  const auto holes = s.rows<4>("holes"), tops = s.rows<4>("tops");
  const int style = static_cast<int>(s.number("style", 0));
  std::array<int, 2> corners = {1, 1};
  if (const Value* given = s.get("corners")) for (std::size_t n = 0; n < 2; n++) corners[n] = static_cast<int>(given->list()->at(n).number());
  const bool sheet = v == 6, boards = v == 7;
  const Recipe surface = facadeOf(v);
  m.panel(width, height, SKIN, surface, holes, {0, middle, 0});
  for (const auto& [a, b, one, two] : tops) {
    if (std::min(one, two) > 0.001) m.box({b - a, SKIN, std::min(one, two)}, {(a + b) / 2, middle, height}, surface, 0, FLOW);
    if (std::fabs(one - two) > 0.001) m.wedge({b - a, SKIN, std::fabs(one - two)}, {(a + b) / 2, middle, height + std::min(one, two)}, surface, one > two);
  }
  const Recipe trim = sheet ? paint({"outer trim", Triple{0.27, 0.285, 0.29}, 0.45, 0.8}) : woodPaint("outer trim wood", {0.62, 0.61, 0.56}, 0.45, 0.8);

  const auto past = [&](std::size_t end, double out) { return std::array{0.0, out, SKIN}[static_cast<std::size_t>(corners[end])]; };
  // Along the bottom, but not across a door.
  const auto strip = [&](double low, double high, double out, const Recipe& material) {
    std::vector<Spot> spans;
    double x = -width / 2 - past(0, out);
    for (const auto& [hx, hz, w, h] : sorted(holes)) if (hz < high && hz + h > low) { spans.push_back({x, hx}); x = hx + w; }
    spans.push_back({x, width / 2 + past(1, out)});
    for (const auto& [a, b] : spans) if (b - a > 0.01) m.box({b - a, out, high - low}, {(a + b) / 2, FACE + out / 2, low}, material, 0);
  };
  const bool hard = !(sheet || boards);
  if (style == 1 && hard) {
    const Recipe stone = concrete(1.1);
    const double out = 0.018;
    for (std::size_t n = 0; n < 2; n++) {
      const int side = n ? 1 : -1, corner = corners[n];
      const double end = width / 2 + past(n, out);
      for (int k = 0; k < (corner ? static_cast<int>((height - 0.12) / 0.3) : 0); k++) {
        const double long_ = std::array{0.36, 0.22}[static_cast<std::size_t>((k + (corner == 2)) % 2)] + (corner == 1 ? out : 0);
        m.box({long_, out, 0.285}, {side * (end - long_ / 2), FACE + out / 2, 0.06 + k * 0.3}, stone, 0);
      }
    }
  } else if (style == 2 && hard) {
    const double a = width / 2 + past(0, 0.004), b = width / 2 + past(1, 0.004), x = (b - a) / 2;
    std::vector<Box> low;
    for (const auto& h : holes) if (h[1] < 1.0) low.push_back({h[0] - x, h[1], h[2], h[3]});
    m.panel(a + b, 1.0, 0.004, paint({"wall paint", Triple{0.12, 0.2, 0.3}, 0.6, 0.5}, {{"under", Triple{0.4, 0.38, 0.34}}, {"under_metal", 0}}), low, {x, FACE + 0.002, 0});
  } else if (style == 3 && hard) {
    strip(2.42, 2.54, 0.022, concrete(1.1));
    strip(2.54, 2.57, 0.04, concrete(1.1));
  }
  if (v == 3 || v == 4) strip(0.0, 0.42, 0.018, v == 3 ? concrete(0.8) : facadeOf(1));      // a plinth
  else if (v == 5) strip(height - 0.3, height - 0.1, 0.015, concrete());
  else if (!hard) {
    strip(0.0, 0.2, 0.012, concrete(0.8));
    for (std::size_t n = 0; n < 2; n++) if (corners[n] == 1) {
      const int side = n ? 1 : -1;
      const double more = tops.empty() ? 0.0 : side < 0 ? tops.front()[2] : tops.back()[3];
      m.box({0.112, 0.112, height + more - 0.2}, {side * (width / 2 - 0.044), FACE - 0.044, 0.2}, trim, 0.001);
    }
  }
  for (const auto& [hx, hz, w, h] : holes) {
    const double x = hx + w / 2;
    const bool door = hz < 0.2;
    if (!hard) {                                  // boards around it
      for (const int side : {-1, 1}) m.box({0.08, 0.022, h + (door ? 0 : 0.08)}, {x + side * (w / 2 + 0.036), FACE + 0.007, hz - (door ? 0 : 0.08)}, trim, 0.002);
      m.box({w + 0.2, 0.034, 0.1}, {x, FACE + 0.011, hz + h - 0.003}, trim, 0.002);
    } else if (v == 0 || v == 1 || v == 8 || v == 5) m.box({w + 0.34, 0.03, 0.15}, {x, FACE - 0.009, hz + h - 0.002}, concrete(), 0.002);      // a lintel
    if (door) m.box({w - 0.004, SKIN + 0.012, 0.03}, {x, middle + 0.004, hz - 0.027}, concrete(0.8), 0.002);      // over the joint between floor and ground, and 3 mm above both
    else m.box({w + 0.1, 0.145, 0.045}, {x, FACE - 0.022, hz - 0.043}, hard ? concrete() : trim, 0.003);
  }
}

void cutGround(Cut& m, int v, const Sizes& s) {
  Box area = {-15, -15, 15, 15};
  if (const Value* given = s.get("area")) for (std::size_t n = 0; n < 4; n++) area[n] = given->list()->at(n).number();
  for (const auto& [a, b, c, d] : around(area, s.rows<4>("gaps"))) m.box({c - a, d - b, 0.1}, {(a + c) / 2, (b + d) / 2, -0.1}, groundOf(v), 0, FLOW);
}

void cutKerb(Cut& m, int v, const Sizes& s) {
  const Recipe stuff = v == 0 ? concrete() : v == 1 ? groundOf(6) : scan({"weathered_planks", 1.6}, {{"value", 1.0}, {"family", "outer boards"}});
  const auto [wide, tall] = std::array{Spot{0.1, 0.05}, Spot{0.1, 0.02}, Spot{0.035, 0.04}}[static_cast<std::size_t>(v)];
  for (const auto& [a, b, c, d] : s.rows<4>("lines")) {
    const double along = std::max(c - a, d - b);
    m.box(c - a > d - b ? Triple{along, wide, tall + 0.05} : Triple{wide, along, tall + 0.05}, {(a + c) / 2, (b + d) / 2, -0.062}, stuff, 0.004);
  }
}

void cutYardWall(Cut& m, int v, const Sizes& s) {
  const double width = s.number("width", 4.0), height = s.number("height", 1.8), thick = v != 6 ? 0.2 : 0.34;
  std::array<bool, 2> ends = {true, true};
  if (const Value* given = s.get("ends")) for (std::size_t n = 0; n < 2; n++) ends[n] = given->list()->at(n).yes();
  const Recipe stuff = v == 0 ? scan({"factory_brick", 1.2}, {{"family", "yard brick"}}) : v == 1 ? scan({"painted_brick", 1.8}, {{"saturation", 0.06}, {"value", 1.05}, {"family", "yard brick"}})
    : v == 2 ? scan({"painted_plaster_wall", 2.0}, {{"value", 1.4}, {"saturation", 0.6}, {"family", "yard plaster"}}) : v == 3 ? facadeOf(5)
    : v == 4 ? scan({"red_brick_03", 1.0}, {{"family", "yard brick"}}) : v == 5 ? scan({"yellow_plaster", 2.0}, {{"family", "yard plaster"}})
    : scan({"concrete_wall_008", 2.7}, {{"saturation", 0.2}, {"value", 0.8}, {"family", "lintel"}});
  m.box({width, thick, height + 0.1}, {0, 0, -0.1}, stuff, 0, FLOW);
  if (v == 0 || v == 3 || v == 2 || v == 6) m.box({width + 0.02, thick + 0.09, 0.05}, {0, 0, height}, concrete(), 0.004);      // a flat coping
  else if (v == 1 || v == 4) m.box({width + 0.02, thick + 0.05, 0.1}, {0, 0, height}, scan({"yard_paving", 1.6}, {{"turn", true}, {"family", "paving"}}), 0.004);      // bricks on edge
  else {                                          // roof tiles
    for (const int side : {-1, 1}) m.box({width + 0.04, 0.19, 0.02}, {0, side * 0.075, height + 0.035}, clayTiles(), 0, turnedBy(-side * 28, 0, 0));
    m.rod(0.035, width + 0.04, {0, 0, height + 0.085}, clayTiles(), {.axis = 'x', .sides = 12});
  }
  if (v == 3 || v == 2) m.box({width, thick + 0.02, 0.3}, {0, 0, -0.1}, concrete(0.8), 0);
  if (v == 6) return;
  const int many = std::max(1, static_cast<int>(whole(width / 3.2)));
  for (int k = 0; k < many + 1; k++) {
    if ((k == 0 && !ends[0]) || (k == many && !ends[1])) continue;
    const double x = -width / 2 + 0.16 + k * (width - 0.32) / many;
    m.box({0.33, thick + 0.13, height + 0.18}, {x, 0, -0.1}, stuff, 0, FLOW);
    m.box({0.4, thick + 0.2, 0.05}, {x, 0, height + 0.08}, concrete(), 0.006);
  }
}

void cutSkylight(Cut& m, int v, const Sizes& s) {
  const double long_ = s.number("long", 0.9), wide = s.number("wide", 0.7), low = s.number("low", 0.2), high = s.number("high", 0.4), top = s.number("top", 0.06), much = s.number("much", 0.0);
  const Recipe white = plain({"shaft white", Triple{0.7, 0.69, 0.65}, 0.8});
  const Recipe frame = paint({"skylight frame", shade(v, Triple{0.12, 0.135, 0.15}, Triple{0.27, 0.285, 0.29}, Triple{0.03, 0.032, 0.036}, Triple{0.12, 0.135, 0.15}), 0.4, 0.4});
  const double slope = std::atan2(high - low, long_), lift = top / std::cos(slope);       // the shaft goes on through the roof
  for (const auto& [x, tall] : {Spot{-1, low}, Spot{1, high}}) m.box({0.02, wide + 0.04, tall + lift}, {x * (long_ / 2 + 0.01), 0, 0}, white, 0);
  for (const int side : {-1, 1}) {
    m.box({long_, 0.02, low + lift}, {0, side * (wide / 2 + 0.01), 0}, white, 0);
    if (high - low > 0.001) m.wedge({long_, 0.02, high - low}, {0, side * (wide / 2 + 0.01), low + lift}, white);
    m.box({long_ + 0.14, 0.06, 0.012}, {0, side * (wide / 2 + 0.035), -0.012}, white, 0.002);      // and a trim below the ceiling
    m.box({0.06, wide + 0.02, 0.012}, {side * (long_ / 2 + 0.035), 0, -0.0118}, white, 0.002);
  }
  const double turn = -degrees(slope), c = std::cos(slope), sine = std::sin(slope), span = long_ / c + 0.02, middle = (low + high) / 2 + lift;
  // In the plane of the roof: along the slope, across, above it.
  const auto on = [&](double along, double y, double up, const Triple& size, const Recipe& stuff) {
    m.box(size, {along * c - up * sine, y, middle + along * sine + up * c - size[2] / 2}, stuff, size[2] > 0.02 ? 0.002 : 0, turnedBy(0, turn, 0));
  };
  for (const int side : {-1, 1}) {                // a rim the glass lies on
    on(0, side * (wide / 2 + 0.035), 0.03, {span + 0.12, 0.05, 0.1}, frame);
    on(side * (span / 2 + 0.03), 0, 0.03, {0.05, wide + 0.03, 0.099}, frame);
  }
  const Recipe pane = glass({"window glass"}, {{"dirt", 0.3}});
  if (v == 0) {
    on(0, 0, 0.086, {span + 0.08, wide + 0.08, 0.008}, pane);
    for (const int side : {-1, 1}) {
      on(0, side * (wide / 2 + 0.03), 0.096, {span + 0.13, 0.04, 0.014}, frame);
      on(side * (span / 2 + 0.035), 0, 0.096, {0.04, wide + 0.03, 0.0135}, frame);
    }
  } else if (v == 1) {                            // a cap of milky plastic
    const Recipe milk = glass({"roof cap", Triple{0.93, 0.95, 0.95}}, {{"rough", 0.35}, {"dirt", 0.25}});
    on(0, 0, 0.13, {span + 0.02, wide + 0.02, 0.006}, milk);
    for (const int side : {-1, 1}) {
      on(0, side * (wide / 2 + 0.03), 0.105, {span + 0.1, 0.006, 0.055}, milk);
      on(side * (span / 2 + 0.03), 0, 0.105, {0.006, wide + 0.05, 0.055}, milk);
    }
  } else if (v == 2) {                            // wired glass between bars
    on(0, 0, 0.086, {span + 0.08, wide + 0.08, 0.008}, glass({"window glass"}, {{"dirt", 0.6}}));
    const int many = std::max(2, static_cast<int>(whole(wide / 0.24)));
    for (int k = 0; k < many + 1; k++) on(0, (static_cast<double>(k) / many - 0.5) * wide, 0.1, {span + 0.1, 0.022, 0.024}, frame);
  } else {                                        // one that opens: it turns about its upper edge
    const double a = slope - radians(42 * much), x = (span / 2) * c - 0.092 * sine, z = middle + (span / 2) * sine + 0.092 * c;
    const auto leaf = [&](double y, const Triple& size, const Recipe& stuff) {
      m.box(size, {x - std::cos(a) * span / 2, y, z - std::sin(a) * span / 2 - size[2] / 2}, stuff, 0, turnedBy(0, -degrees(a), 0));
    };
    leaf(0, {span, wide, 0.008}, pane);
    for (const int side : {-1, 1}) leaf(side * (wide / 2 + 0.01), {span + 0.08, 0.05, 0.035}, frame);
    for (const double along : {0.0, span}) m.box({0.05, wide - 0.02, 0.034}, {x - std::cos(a) * along, 0, z - std::sin(a) * along - 0.017}, frame, 0, turnedBy(0, -degrees(a), 0));
    if (much > 0.05) {                            // the stays that hold it up
      const Spot end = {x - std::cos(a) * span * 0.95, z - std::sin(a) * span * 0.95}, foot = {-span / 2 * c * 0.9 - 0.05 * sine, middle - span / 2 * sine * 0.9 + 0.06};
      const double reach = hypot(end[0] - foot[0], end[1] - foot[1]);
      for (const int side : {-1, 1}) m.rod(0.007, reach, {(end[0] + foot[0]) / 2, side * (wide / 2 + 0.02), (end[1] + foot[1]) / 2}, steel(), {.sides = 10, .turn = Triple{0, degrees(std::atan2(end[0] - foot[0], end[1] - foot[1])), 0}});
    }
  }
}

void cutRoof(Cut& m, int v, const Sizes& s) {
  RoofShape shape{Roofing::Lean, 0.15, -2, 2};
  if (const Value* given = s.get("shape")) {
    const auto& row = *given->list();
    const std::string& kind = *row.at(0).text();
    shape = {kind == "flat" ? Roofing::Flat : kind == "lean" ? Roofing::Lean : Roofing::Gable, row.at(1).number(), row.at(2).number(), row.at(3).number()};
  }
  const auto parts = s.rows<4>("parts");
  const auto edges = rims(s);
  const double over = s.number("over", 0.3), edge = 0.022;
  const Recipe trim = woodPaint("roof edge", shade(v, Triple{0.12, 0.135, 0.15}, Triple{0.62, 0.61, 0.56}, Triple{0.12, 0.135, 0.15}, Triple{0.05, 0.11, 0.085}, Triple{0.62, 0.61, 0.56}, Triple{0.03, 0.032, 0.036}, Triple{0.27, 0.285, 0.29}), 0.45, 0.8);
  if (v < 2) return flatRoof(m, v, parts, edges, trim, edge);
  const Recipe deck = scan({"wood_planks", 1.5}, {{"value", 1.1}, {"family", "outer boards"}});
  const bool clay = v == 4;
  const Recipe cover = v == 2 ? sheetIron() : v == 3 ? paint({"seam roof", Triple{0.12, 0.135, 0.15}, 0.42, 0.4}) : v == 4 ? clayTiles()
    : v == 5 ? scan({"factory_brick", 2.6}, {{"saturation", 0.08}, {"value", 0.7}, {"family", "roof slate"}}) : scan({"dirty_concrete", 1.6}, {{"value", 0.6}, {"family", "roof felt"}});
  const double middle = (shape.low + shape.high) / 2, top = 0.022 + std::array{0.02, 0.012, 0.03, 0.03, 0.03}[static_cast<std::size_t>(v - 2)];
  for (const auto& [a, b, c, d] : parts) {
    const double x = (a + c) / 2, wide = c - a;
    for (const auto& [y0, y1] : halves(shape, b, d)) {
      tilted(m, shape, x, wide, y0, y1, 0, 0.022, deck);
      const bool up = rise(shape, y1) > rise(shape, y0);
      if (v == 2 || v == 3) tilted(m, shape, x, wide, y0, y1, 0.022, top - 0.022, cover, 0.0, true);
      else {                                      // in rows, each over the one below
        const double step = clay ? 0.36 : 0.27;
        std::vector<double> lines = {y0};
        for (int k = static_cast<int>(std::floor((y0 - shape.low) / step)) + 1; k < static_cast<int>(std::ceil((y1 - shape.low) / step)); k++)
          if (const double line = shape.low + k * step; y0 + 0.03 < line && line < y1 - 0.03) lines.push_back(line);
        lines.push_back(y1);
        const std::size_t rows = lines.size() - 1;                           // their lines go on past a hole
        for (std::size_t n = 0; n < rows; n++) {
          const double low = lines[n], high = lines[n + 1], more = std::min(0.06, (high - low) / 4);
          tilted(m, shape, x, wide, low - (up || n == 0 ? 0 : more), high + (up && n < rows - 1 ? more : 0), 0.026, 0.014, cover, 2.6, true);
        }
      }
      if (v == 3)                                 // standing seams
        for (int k = static_cast<int>(std::ceil((a + 0.02) / 0.46)); k < static_cast<int>(std::floor((c - 0.02) / 0.46)) + 1; k++) tilted(m, shape, k * 0.46, 0.022, y0, y1, top - 0.002, 0.034, cover);
      if (clay) {
        const double z0 = rise(shape, y0), z1 = rise(shape, y1);
        const auto [turn, along] = slant(y0, z0, y1, z1);
        const double r = radians(turn);
        for (int k = static_cast<int>(std::ceil((a + 0.05) / 0.23)); k < static_cast<int>(std::floor((c - 0.05) / 0.23)) + 1; k++)
          m.rod(0.062, along, {k * 0.23, (y0 + y1) / 2 - std::sin(r) * 0.034, (z0 + z1) / 2 + std::cos(r) * 0.034}, cover, {.bevel = 0, .sides = 12, .turn = Triple{turn - 90, 0, 0}});
      }
    }
    if (shape.kind == Roofing::Gable && b < middle && middle < d) {
      const double z = rise(shape, middle);
      for (const auto& [y0, y1] : {Spot{middle - 0.15, middle}, Spot{middle, middle + 0.15}}) tilted(m, shape, x, wide + 0.03, y0, y1, top + (clay ? 0.05 : v == 3 ? 0.036 : 0.012), 0.012, clay ? cover : trim);
      m.rod(clay ? 0.075 : 0.03, wide + 0.03, {x, middle, z + top + (clay ? 0.07 : 0.045)}, clay ? cover : trim, {.axis = 'x', .bevel = 0, .sides = 16});
    }
  }
  for (const auto& one : edges) {
    const int way = one.side < 2 ? 1 : -1;
    if (one.side % 2 == 0) {                      // along the slope's foot, or its top
      const double z = rise(shape, one.line), a = one.a - edge * !one.moreA, b = one.b + edge * !one.moreB;
      m.box({b - a, edge, 0.17}, {(a + b) / 2, one.line + way * edge / 2, z - 0.1}, trim, 0);
      if (v != 3) {                               // the ends of the rafters
        const double inner = one.line - way * over;
        for (int k = static_cast<int>(std::ceil((a + 0.1) / 0.6)); k < static_cast<int>(std::floor((b - 0.1) / 0.6)) + 1; k++)
          tilted(m, shape, k * 0.6, 0.045, std::min(inner, one.line), std::max(inner, one.line), -0.085, 0.085, deck);
      }
    } else for (const auto& [y0, y1] : halves(shape, one.a, one.b)) tilted(m, shape, one.line + way * edge / 2, edge, y0, y1, -0.09, 0.16 + (clay ? 0.05 : 0.0), trim);
  }
}

void cutGutter(Cut& m, int v, const Sizes& s) {
  const auto runs = s.rows<5>("runs"), pipes = s.rows<5>("pipes");
  const double ground = s.number("ground", -2.8), r = 0.036;
  const Recipe stuff = v == 0 ? plain({"gutter plastic", Triple{0.62, 0.61, 0.57}, 0.4}) : v == 1 ? plain({"zinc", Triple{0.4, 0.42, 0.43}, 0.5, 1.0}) : paint({"gutter paint", Triple{0.03, 0.032, 0.036}, 0.42, 0.6});
  for (const auto& [a, b, from, way, z] : runs) {
    const double y = from + way * 0.022, long_ = b - a, x = (a + b) / 2;
    m.box({long_, 0.075, 0.005}, {x, y + way * 0.055, z - 0.055}, stuff, 0);
    m.box({long_, 0.005, 0.075}, {x, y + way * 0.007, z - 0.053}, stuff, 0, turnedBy(way * 12, 0, 0));
    m.box({long_, 0.005, 0.075}, {x, y + way * 0.103, z - 0.053}, stuff, 0, turnedBy(-way * 12, 0, 0));
    m.box({long_, 0.014, 0.012}, {x, y + way * 0.111, z + 0.014}, stuff, 0);
    for (const double end : {a, b}) m.box({0.005, 0.108, 0.076}, {end, y + way * 0.055, z - 0.055}, stuff, 0);
  }
  const auto leg = [&](double x, double y0, double z0, double y1, double z1) {
    m.rod(r, hypot(y1 - y0, z1 - z0), {x, (y0 + y1) / 2, (z0 + z1) / 2}, stuff, {.bevel = 0, .sides = 16, .turn = Triple{degrees(std::atan2(-(y1 - y0), z1 - z0)), 0, 0}});
  };
  for (const auto& [x, y, way, z, wall] : pipes) {
    const double near = wall + way * 0.055;
    double out = y + way * 0.077, high = z - 0.05;
    if (runs.empty()) {                           // from a flat roof: a box that catches the water
      high = z - 0.2; out = near;
      m.box({0.24, 0.2, 0.2}, {x, wall + way * 0.1, z - 0.24}, stuff, 0);
      m.box({0.27, 0.23, 0.02}, {x, wall + way * 0.115, z - 0.045}, stuff, 0);
    }
    const double bend = high - 0.1 - std::fabs(out - near) * 0.6;
    leg(x, out, high - 0.09, out, high + 0.01);
    if (std::fabs(out - near) > 0.02) leg(x, out, high - 0.08, near, bend - 0.02);
    m.rod(r, bend - ground - 0.16, {x, near, ground + 0.16}, stuff, {.bevel = 0, .sides = 16});
    leg(x, near, ground + 0.18, near + way * 0.1, ground + 0.06);
    for (int k = 0; k < 3; k++) {                 // what holds it
      m.box({0.1, 0.075, 0.026}, {x, wall + way * 0.036, ground + 0.4 + k * (bend - ground - 0.6) / 2}, stuff, 0);
      m.rod(r + 0.006, 0.06, {x, near, ground + 0.44 + k * (bend - ground - 0.6) / 2}, stuff, {.bevel = 0, .sides = 16});
    }
  }
}

void cutChimney(Cut& m, int v, const Sizes& s) {
  const double down = s.number("down", 0.3), up = s.number("up", 0.9);
  const Recipe lead = plain({"lead", Triple{0.17, 0.175, 0.185}, 0.6, 0.8});
  if (v == 0 || v == 2) {
    const double w = v == 0 ? 0.62 : 0.5, d = v == 0 ? 0.46 : 0.5;
    m.box({w, d, down + up}, {0, 0, -down}, facadeOf(v == 0 ? 1 : 3), 0, FLOW);
    m.box({w + 0.07, d + 0.07, 0.05}, {0, 0, up - 0.14}, concrete(0.8), 0);
    m.box({w + 0.12, d + 0.12, 0.07}, {0, 0, up}, concrete(0.8), 0);
    m.box({w + 0.05, d + 0.05, 0.1}, {0, 0, 0.0}, lead, 0);
    for (const double x : v == 0 ? std::vector<double>{-0.14, 0.14} : std::vector<double>{0}) {
      m.rod(0.095, 0.26, {x, 0, up + 0.07}, clayTiles(), {.bevel = 0, .sides = 20});
      m.rod(0.11, 0.035, {x, 0, up + 0.3}, clayTiles(), {.bevel = 0, .sides = 20});
      m.rod(0.075, 0.004, {x, 0, up + 0.334}, darkHole(), {.bevel = 0, .sides = 20});
    }
    return;
  }
  const double r = v == 1 ? 0.09 : 0.065;
  const Recipe pipe = v == 1 ? steel() : paint({"flue", Triple{0.03, 0.032, 0.036}, 0.5, 0.8});
  m.rod(r, down + up, {0, 0, -down}, pipe, {.bevel = 0, .sides = 24});
  m.rod(r + 0.03, 0.05, {0, 0, -0.01}, lead, {.bevel = 0, .sides = 24});
  for (const double z : {up * 0.35, up * 0.75}) m.rod(r + 0.006, 0.03, {0, 0, z}, pipe, {.bevel = 0, .sides = 24});
  for (const auto& [x, y] : {Spot{r - 0.01, 0}, Spot{-r + 0.01, 0}, Spot{0, r - 0.01}, Spot{0, -r + 0.01}}) m.box({0.012, 0.012, 0.1}, {x, y, up - 0.01}, pipe, 0);
  m.rod(r + 0.05, 0.05, {0, 0, up + 0.08}, pipe, {.top = 0.03, .bevel = 0, .sides = 24});
}

void cutShutters(Cut& m, int v, const Sizes& s) {
  const double width = s.number("width", 1.2), height = s.number("height", 1.1), leaf = width / 2;
  const Recipe colour = woodPaint("shutter wood", shade(v, Triple{0.05, 0.11, 0.085}, Triple{0.12, 0.2, 0.3}, Triple{0.36, 0.028, 0.02}), 0.45, 0.7);
  for (const int side : {-1, 1}) {
    const double x = side * (width / 2 + 0.07 + leaf / 2);
    if (v == 0) {                                 // planks
      const int many = std::max(2, static_cast<int>(whole(leaf / 0.11)));
      for (int k = 0; k < many; k++) m.box({leaf / many - 0.004, 0.018, height}, {x + (k + 0.5) * leaf / many - leaf / 2, -0.03, 0}, colour, 0.002);
      for (const double z : {0.12, height - 0.2}) {
        m.box({leaf - 0.02, 0.018, 0.08}, {x, -0.012, z}, colour, 0.002);
        m.box({leaf - 0.04, 0.004, 0.028}, {x, -0.041, z + 0.026}, darkSteel(), 0);
      }
    } else {
      for (const int t : {-1, 1}) m.box({0.05, 0.028, height}, {x + t * (leaf - 0.05) / 2, -0.026, 0}, colour, 0.002);
      for (const double z : {0.0, height / 2 - 0.03, height - 0.06}) m.box({leaf - 0.09, 0.027, 0.06}, {x, -0.026, z}, colour, 0.002);
      if (v == 1) {                               // slats
        const int many = static_cast<int>(whole((height - 0.12) / 0.055));
        for (int k = 0; k < many; k++) m.box({leaf - 0.095, 0.007, 0.05}, {x, -0.024, 0.06 + k * (height - 0.12) / many}, colour, 0, turnedBy(-28, 0, 0));
      } else {
        m.box({leaf - 0.09, 0.012, height - 0.1}, {x, -0.024, 0.05}, colour, 0);
        for (const auto& [z, tall] : {Spot{0.09, height / 2 - 0.15}, Spot{height / 2 + 0.06, height / 2 - 0.15}}) m.box({leaf - 0.16, 0.022, tall}, {x, -0.026, z}, colour, 0.003);
      }
    }
    for (const double z : {0.14, height - 0.18}) m.box({0.07, 0.01, 0.03}, {x - side * (leaf / 2 + 0.03), -0.01, z}, darkSteel(), 0);      // hinges
  }
}

}  // namespace maker
