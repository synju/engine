// The garden shed, the inside and doors of a garage, and wires and awnings. As sheds.py and lines.py draw them.
#include <algorithm>
#include <cmath>

#include "cut.h"

namespace maker {
namespace {

constexpr int LONGEST = -1;
constexpr double SKIN = 0.10;                     // of a garage wall
constexpr Spot BAY = {2.5, 2.15}, SHED_DOOR = {0.84, 1.9};               // the hole of a garage door, and of a shed's
const Cut::More FLOW{{}, true, LONGEST};
Cut::More turnedBy(double x, double y, double z, bool flow = false) { return {{x, y, z}, flow, LONGEST}; }
Recipe planks() { return scan({"wood_planks", 1.5}, {{"value", 1.1}, {"family", "outer boards"}}); }
Recipe weathered() { return scan({"weathered_planks", 1.6}, {{"value", 1.2}, {"family", "outer boards"}}); }
Recipe roughWood() { return scan({"rough_wood", 0.8}, {{"turn", true}}); }
Recipe shedGlass() { return glass({"shed glass", Triple{0.94, 0.97, 0.95}}); }

/** Draws on a door that opens outwards. way: 1 when its hinge is on the left. */
class Hinged {
public:
  Hinged(Cut& on, double x_, double y_, int way_, double degrees_) : m(on), x(x_), y(y_), way(way_), turn(degrees_) {
    const double a = radians(degrees_);
    ahead = {way * std::cos(a), -std::sin(a)}; inward = {way * std::sin(a), std::cos(a)};
  }
  /** A box so far from the hinge, so wide; so far inwards, so thick; from that height, so high. */
  void box(double u, double wide, double w, double thick, double z, double high, const Recipe& material, bool flow = false) const {
    u += wide / 2; w += thick / 2;
    m.box({wide, thick, high}, {x + u * ahead[0] + w * inward[0], y + u * ahead[1] + w * inward[1], z}, material, flow ? 0 : 0.002, turnedBy(0, 0, -way * turn, flow));
  }
private:
  Cut& m;
  double x, y;
  int way;
  double turn;
  Spot ahead{}, inward{};
};

struct Pane { int side; double at; };             // the window of a shed: in which side, where along it

struct Shed {
  int v;
  double width, depth, high, slope, door, much;
  bool gable;
  int way;
  std::optional<Pane> window;
  double x1, y1, t, up;
  Recipe skin, trim;
  bool rises(int side) const { return !gable && side == 1; }
};

void shedWalls(Cut& m, const Shed& s) {
  const auto [dw, dh] = SHED_DOOR;
  for (const bool front : {true, false}) {
    const double y = front ? -s.y1 + s.t / 2 : s.y1 - s.t / 2;
    m.panel(s.width, s.high, s.t, s.skin, front ? std::vector<Box>{{s.door - dw / 2, 0, dw, dh}} : std::vector<Box>{}, {0, y, 0});
    if (s.gable) {
      m.wedge({s.x1, s.t, s.up}, {-s.x1 / 2, y, s.high}, s.skin);
      m.wedge({s.x1, s.t, s.up}, {s.x1 / 2, y, s.high}, s.skin, true);
    } else m.wedge({s.width, s.t, s.up}, {0, y, s.high}, s.skin);
  }
  const double deep = s.depth - 2 * s.t;
  const Recipe pane = shedGlass();
  for (const int side : {-1, 1}) {
    const double x = side * (s.x1 - s.t / 2), tall = s.high + (s.rises(side) ? s.up : 0);
    if (!s.window || s.window->side != side) { m.box({s.t, deep, tall}, {x, 0, 0}, s.skin, 0, FLOW); continue; }
    const double y = s.window->at, half = 0.3, z0 = 1.35, z1 = dh;       // its top on one line with the door's
    m.box({s.t, deep, z0}, {x, 0, 0}, s.skin, 0, FLOW);
    m.box({s.t, deep, tall - z1}, {x, 0, z1}, s.skin, 0, FLOW);
    for (const auto& [a, b] : {Spot{-deep / 2, y - half}, Spot{y + half, deep / 2}}) m.box({s.t, b - a, z1 - z0}, {x, (a + b) / 2, z0}, s.skin, 0, FLOW);
    m.box({0.004, 2 * half, z1 - z0}, {x, y, z0}, pane, 0);
    for (const double a : {-half, 0.0, half}) m.box({s.t + 0.024, 0.035, z1 - z0 + 0.03}, {x, y + a, z0 - 0.015}, s.trim, 0.002);
    for (const double z : {z0 - 0.02, z1 - 0.015}) m.box({s.t + 0.03, 2 * half + 0.05, 0.035}, {x, y, z}, s.trim, 0.002);
  }
}

void shedRoof(Cut& m, const Shed& s) {
  const Recipe cover = s.v == 0 ? plain({"roof felt", Triple{0.045, 0.046, 0.05}, 0.95}, {{"bump", 1.0}, {"grain", 220}}) : s.v == 1 ? s.skin : s.trim;
  const double a = std::atan(s.slope), over = 0.14, turn = degrees(a), deep = s.depth + 2 * over;
  struct Half { double from, to; int side; };
  struct Layer { double low, thick; Recipe stuff; };
  std::vector<Layer> layers;
  if (s.v == 0) layers = {{0.0, 0.018, planks()}, {0.018, 0.012, cover}};
  else layers = {{0.0, 0.02, cover}};
  for (const auto& [x0, x2, side] : s.gable ? std::vector<Half>{{-s.x1 - over, 0.0, -1}, {0.0, s.x1 + over, 1}} : std::vector<Half>{{-s.x1 - over, s.x1 + over, -1}}) {
    const double middle = (x0 + x2) / 2, wide = (x2 - x0) / std::cos(a), z = s.high + s.slope * (side < 0 ? s.x1 + middle : s.x1 - middle);
    for (const auto& [low, thick, stuff] : layers) {
      const double off = low + thick / 2;
      m.box({wide, deep, thick}, {middle + side * std::sin(a) * off, 0, z + std::cos(a) * off - thick / 2}, stuff, 0, turnedBy(0, side * turn, 0));
    }
    for (const double y : {-deep / 2, deep / 2}) m.box({wide, 0.02, 0.09}, {middle, y, z - 0.055}, s.trim, 0.002, turnedBy(0, side * turn, 0));      // a board along its edge
    if (s.v == 0) {                               // rafters
      const int many = static_cast<int>(s.depth / 0.6);
      for (int k = 1; k < many + 1; k++) m.box({wide - 0.3, 0.045, 0.07}, {middle, -s.y1 + k * s.depth / (many + 1), z - 0.075}, roughWood(), 0.002, turnedBy(0, side * turn, 0));
    }
  }
  if (s.gable) m.box({0.16, deep, 0.012}, {0, 0, s.high + s.up + 0.026}, cover, 0.004);
}

/** What holds it up inside, its corner boards and its ribs. */
void shedFrame(Cut& m, const Shed& s) {
  if (s.v == 0) {
    const Recipe beam = roughWood();
    const int many = static_cast<int>(s.depth / 0.6), across = static_cast<int>(s.width / 0.6);
    for (const int side : {-1, 1}) {
      for (int k = 0; k < many + 2; k++) {
        const double y = -s.y1 + 0.05 + k * (s.depth - 0.1) / (many + 1);
        if (!(s.window && s.window->side == side && std::fabs(y - s.window->at) < 0.33)) m.box({0.05, 0.045, s.high}, {side * (s.x1 - s.t - 0.025), y, 0}, beam, 0.002);
      }
      m.box({0.04, s.depth - 0.1, 0.06}, {side * (s.x1 - s.t - 0.025), 0, 1.0}, beam, 0.002);
    }
    for (int k = 1; k < across + 1; k++) m.box({0.045, 0.05, s.high}, {-s.x1 + k * s.width / (across + 1), s.y1 - s.t - 0.025, 0}, beam, 0.002);
    m.box({s.width - 0.1, 0.04, 0.06}, {0, s.y1 - s.t - 0.025, 1.0}, beam, 0.002);
  } else for (const double z : {0.0, 1.02, s.high - 0.05}) {
    for (const int side : {-1, 1})
      if (!(s.window && s.window->side == side && 0.5 < z && z < 1.9)) m.box({0.03, s.depth - 0.06, 0.05}, {side * (s.x1 - s.t - 0.015), 0, z}, s.trim, 0.002);
    m.box({s.width - 0.06, 0.03, 0.05}, {0, s.y1 - s.t - 0.015, z}, s.trim, 0.002);
  }
  for (const int side : {-1, 1}) for (const int y : {-1, 1}) m.box({0.075, 0.075, s.high + (s.rises(side) ? s.up : 0) - 0.01}, {side * (s.x1 - 0.026), y * (s.y1 - 0.026), 0}, s.trim, 0.002);
  if (s.v == 2)                                   // moulded ribs
    for (const double y : {-s.y1, s.y1}) for (int k = 1; k < static_cast<int>(s.width / 0.3); k++) {
      const double x = -s.x1 + k * 0.3;
      if (y > 0 || std::fabs(x - s.door) > SHED_DOOR[0] / 2 + 0.05) m.box({0.07, 0.016, s.high - 0.06}, {x, y, 0.03}, s.skin, 0.007);
    }
}

void shedDoor(Cut& m, const Shed& s) {
  const auto [dw, dh] = SHED_DOOR;
  for (const int side : {-1, 1}) m.box({0.05, s.t + 0.05, dh + 0.04}, {s.door + side * (dw / 2 + 0.022), -s.y1 + s.t / 2, 0}, s.trim, 0.002);
  m.box({dw + 0.1, s.t + 0.05, 0.05}, {s.door, -s.y1 + s.t / 2, dh - 0.003}, s.trim, 0.002);
  const Hinged leaf(m, s.door - s.way * (dw / 2 - 0.004), -s.y1 - 0.006, s.way, s.much);
  const double wide = dw - 0.01;
  if (s.v == 0) {
    for (int k = 0; k < 6; k++) leaf.box(k * wide / 6, wide / 6 - 0.003, 0, 0.02, 0.012, dh - 0.02, s.skin, true);
    for (const double z : {0.2, 0.95, 1.65}) leaf.box(0.03, wide - 0.06, 0.02, 0.022, z, 0.1, s.skin);
  } else {
    leaf.box(0, wide, 0, 0.022, 0.012, dh - 0.02, s.skin, true);
    for (const double z : {0.02, 0.93, dh - 0.09}) leaf.box(0.02, wide - 0.04, -0.008, 0.038, z, 0.07, s.trim);
  }
  for (const double z : {0.24, 1.69}) leaf.box(-0.015, s.v == 0 ? 0.34 : 0.08, -0.006, 0.006, z, 0.035, darkSteel());
  leaf.box(wide - 0.1, 0.05, -0.012, 0.012, 0.95, 0.12, darkSteel());
  leaf.box(wide - 0.085, 0.02, -0.05, 0.04, 0.99, 0.02, darkSteel());
}

/** A garage door that tilts up under the ceiling. */
void tiltDoor(Cut& m, double x, double y, double much, double high, const Recipe& leaf, const Recipe& iron) {
  const auto [bw, bh] = BAY;
  for (const int side : {-1, 1}) {
    m.box({0.035, 2.0, 0.05}, {x + side * (bw / 2 - 0.03), y + 1.03, bh + 0.05}, steel(), 0.001);
    m.box({0.03, 0.03, high - bh - 0.2}, {x + side * (bw / 2 - 0.03), y + 1.95, bh + 0.09}, steel(), 0.001);
  }
  const double a = radians(87 * much), long_ = bh - 0.05;
  const Spot top = {y + 0.02 + 1.5 * much, bh + 0.0 - 0.02 * much}, up = {std::sin(a), std::cos(a)}, out = {-std::cos(a), std::sin(a)};
  // s: how far its middle is below the top edge
  const auto strip = [&](double s, double tall, double off, double thick, double wide, const Recipe& material, double at = 0.0) {
    m.box({wide, thick, tall}, {x + at, top[0] - s * up[0] + off * out[0], top[1] - s * up[1] + off * out[1] - tall / 2}, material, 0.002, turnedBy(-degrees(a), 0, 0, &material == &leaf));
  };
  constexpr int ROWS = 9;
  for (int k = 0; k < ROWS; k++) strip((k + 0.5) * long_ / ROWS, long_ / ROWS - 0.006, 0.012, 0.024, bw - 0.05, leaf);
  for (const double at : {-bw / 2 + 0.09, 0.0, bw / 2 - 0.09}) strip(long_ / 2, long_, -0.018, 0.035, 0.045, iron, at);      // its frame, inside
  strip(0.03, 0.05, -0.018, 0.035, bw - 0.06, iron);
  strip(long_ - 0.03, 0.05, -0.018, 0.035, bw - 0.06, iron);
  strip(long_ - 0.8, 0.03, 0.05, 0.02, 0.14, blackPlastic());
  strip(long_ - 0.8, 0.06, 0.03, 0.02, 0.04, blackPlastic());
}

void pairOfDoors(Cut& m, double x, double much, double depth, const Recipe& stuff) {
  const auto [bw, bh] = BAY;
  for (const int way : {1, -1}) {
    const double angle = 112 * (way == 1 ? much : std::min(1.0, much * 1.15)), wide = bw / 2 - 0.02;
    const Hinged leaf(m, x - way * (bw / 2 - 0.012), -depth / 2 + 0.01, way, angle);
    for (int k = 0; k < 7; k++) leaf.box(k * wide / 7, wide / 7 - 0.003, 0, 0.024, 0.02, bh - 0.04, stuff, true);
    for (const double z : {0.18, 1.0, 1.85}) {
      leaf.box(0.03, wide - 0.06, 0.024, 0.03, z, 0.12, stuff);
      leaf.box(-0.02, 0.62, -0.007, 0.007, z + 0.035, 0.045, darkSteel());
    }
    leaf.box(wide - 0.11, 0.035, -0.045, 0.02, 0.95, 0.2, darkSteel());
    for (const double z : {0.97, 1.11}) leaf.box(wide - 0.105, 0.025, -0.026, 0.026, z, 0.02, darkSteel());
  }
}

}  // namespace

void cutShed(Cut& m, int v, const Sizes& sizes) {
  std::string kind = "gable";
  double slope = 0.35;
  if (const Value* roof = sizes.get("roof")) { kind = *roof->list()->at(0).text(); slope = roof->list()->at(1).number(); }
  std::optional<Pane> window;
  if (const Value* given = sizes.get("window")) window = Pane{static_cast<int>(given->list()->at(0).number()), given->list()->at(1).number()};
  Shed s{v, sizes.number("width", 2.4), sizes.number("depth", 2.4), sizes.number("high", 2.1), slope, sizes.number("door", 0.0), sizes.number("much", 50.0), kind == "gable",
    static_cast<int>(sizes.number("way", 1)), window, 0, 0, 0, 0, {}, {}};
  s.x1 = s.width / 2; s.y1 = s.depth / 2; s.t = v == 0 ? 0.022 : v == 1 ? 0.014 : 0.03;
  s.up = slope * s.width * (s.gable ? 0.5 : 1.0);
  s.skin = v == 0 ? weathered() : v == 1 ? scan({"corrugated_iron_02", 2.7}, {{"value", 1.6}, {"metal", 0.6}, {"family", "outer sheet"}}) : plain({"shed plastic", Triple{0.42, 0.4, 0.35}, 0.5}, {{"bump", 0.25}, {"grain", 220}});
  s.trim = v == 0 ? woodPaint("shed trim", {0.62, 0.61, 0.56}, 0.45, 0.8) : v == 1 ? paint({"shed metal trim", Triple{0.05, 0.11, 0.085}, 0.45, 0.8}) : plain({"shed plastic dark", Triple{0.06, 0.07, 0.066}, 0.5});
  const Recipe floor = v == 0 ? planks() : v == 1 ? scan({"concrete_wall_008", 2.7}, {{"saturation", 0.25}, {"family", "lintel"}}) : plain({"shed floor", Triple{0.12, 0.12, 0.115}, 0.7}, {{"bump", 0.4}});
  m.box({s.width - 0.01, s.depth - 0.01, 0.0118}, {0, 0, -0.0118}, floor, 0);
  shedWalls(m, s);
  shedRoof(m, s);
  shedFrame(m, s);
  shedDoor(m, s);
}

void cutGarage(Cut& m, int v, const Sizes& sizes) {
  const double width = sizes.number("width", 3.4), depth = sizes.number("depth", 5.8), high = sizes.number("high", 2.7), x1 = width / 2 - SKIN, y1 = depth / 2 - SKIN;
  const bool flat = sizes.yes("flat", true);
  const Recipe wood = roughWood();
  if (flat) m.box({2 * x1, 2 * y1, 0.022}, {0, 0, high - 0.022}, planks(), 0, FLOW);
  const int many = static_cast<int>(whole(2 * y1 / (flat ? 0.6 : 1.3)));
  for (int k = 1; k < many; k++) m.box({2 * x1, 0.06, 0.15}, {0, -y1 + k * 2 * y1 / many, high - 0.17}, wood, 0.002);
  const auto [bw, bh] = BAY;
  const Recipe leaf = v == 0 ? weathered() : v == 1 ? paint({"garage door", Triple{0.27, 0.285, 0.29}, 0.42, 0.6}) : paint({"garage door light", Triple{0.62, 0.61, 0.56}, 0.42, 0.6});
  const Recipe iron = paint({"roll-up frame", Triple{0.27, 0.285, 0.29}, 0.45, 0.8});
  Value::List doors = {Value::List{0.0, "tilt", 0.6}};
  if (const Value* given = sizes.get("doors")) doors = *given->list();
  for (const auto& one : doors) {
    const double x = one.list()->at(0).number(), much = one.list()->at(2).number(), y = -y1 + 0.045;       // just behind the wall
    const std::string& kind = *one.list()->at(1).text();
    if (kind != "roll") {
      for (const int side : {-1, 1}) m.box({0.09, 0.08, bh + 0.05}, {x + side * (bw / 2 + 0.03), y, 0}, iron, 0.002);
      m.box({bw + 0.15, 0.08, 0.09}, {x, y, bh - 0.01}, iron, 0.002);
    }
    if (kind == "tilt") tiltDoor(m, x, y, much, high, leaf, iron);
    else if (kind == "pair") pairOfDoors(m, x, much, depth, leaf);
  }
  if (const Value* window = sizes.get("window")) {
    const auto at = [&](std::size_t n) { return window->list()->at(n).number(); };
    const double y = at(1), wide = at(2), tall = at(3), z = at(4), x = at(0) * (width / 2 - 0.055);
    const Recipe& frame = v != 1 ? leaf : iron;
    m.box({0.005, wide, tall}, {x, y, z}, shedGlass(), 0);
    for (const double a : {-wide / 2 + 0.02, 0.0, wide / 2 - 0.02}) m.box({0.05, 0.04, tall}, {x, y + a, z}, frame, 0.002);
    for (const double a : {z, z + tall - 0.04}) m.box({0.05, wide, 0.04}, {x, y, a}, frame, 0.002);
  }
}

void cutWires(Cut& m, int, const Sizes& s) {
  const Recipe stuff = plain({"power line", Triple{0.02, 0.02, 0.021}, 0.6});
  for (const auto& [x0, y0, z0, x1, y1, z1, sag, thick] : s.rows<8>("lines")) {          // from, to, how far it sags, how thick
    const int many = std::max(5, std::min(14, static_cast<int>(whole(dist(Triple{x0, y0, z0}, Triple{x1, y1, z1}) / 1.1))));
    std::vector<Triple> spots;
    for (int k = 0; k <= many; k++) {
      const double t = static_cast<double>(k) / many;
      spots.push_back({x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, z0 + (z1 - z0) * t - 4 * sag * t * (1 - t)});
    }
    for (std::size_t k = 0; k + 1 < spots.size(); k++) {
      const Triple &a = spots[k], &b = spots[k + 1], way = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
      const double along = length<3>(way);
      m.rod(thick, along * 1.004, {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2}, stuff,
        {.bevel = 0, .sides = 8, .turn = Triple{0, degrees(std::acos(way[2] / along)), degrees(std::atan2(way[1], way[0]))}});
    }
  }
}

void cutAwning(Cut& m, int v, const Sizes& s) {
  const double width = s.number("width", 1.6), out = s.number("out", 1.0), drop = s.number("drop", 0.35);
  const Recipe light = plain({"awning light", Triple{0.7, 0.68, 0.62}, 0.85}, {{"bump", 0.3}, {"grain", 300}}), dark = plain({"awning", Triple{0.24, 0.09, 0.05}, 0.85}, {{"bump", 0.3}, {"grain", 300}});
  const double turn = degrees(std::atan2(drop, out)), long_ = hypot(out, drop);
  m.box({width, 0.07, 0.07}, {0, -0.036, -0.02}, steel(), 0.004);
  const int many = v == 0 ? std::max(4, static_cast<int>(whole(width / 0.17))) : 1;
  const Recipe cloth = v == 2 ? plain({"awning sheet", Triple{0.5, 0.52, 0.5}, 0.35}) : dark;
  for (int k = 0; k < many; k++) {
    const double x = -width / 2 + (k + 0.5) * width / many;
    const Recipe& stuff = v == 0 && k % 2 ? light : cloth;
    m.box({width / many, long_, 0.005}, {x, -out / 2 - 0.02, -drop / 2 + 0.02}, stuff, 0, turnedBy(turn, 0, 0));
    if (v < 2) m.box({width / many, 0.005, 0.12}, {x, -out - 0.022, -drop - 0.1}, stuff, 0);
  }
  m.rod(0.016, width, {0, -out - 0.015, -drop + 0.012}, steel(), {.axis = 'x', .sides = 12});
  for (const int side : {-1, 1}) {                // its arms, from lower on the wall
    const double x = side * (width / 2 - 0.06), low = -drop - 0.12;
    const Spot a = {-0.02, low}, b = {-out, -drop + 0.005};
    m.rod(0.011, dist(a, b), {x, (a[0] + b[0]) / 2, (a[1] + b[1]) / 2}, darkSteel(), {.sides = 10, .turn = Triple{degrees(std::atan2(-(b[0] - a[0]), b[1] - a[1])), 0, 0}});
    m.box({0.05, 0.02, 0.12}, {x, -0.01, low - 0.06}, darkSteel(), 0.003);
  }
}

}  // namespace maker
