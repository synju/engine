// Doors and windows in their holes: which are open and how far, and the doors between rooms.
#include "room.h"

namespace maker {

/** A door or window in its hole, some of them open. Returns how far, 0 to 1. */
double Room::hangIn(What what, int v, const Place& where) {
  const std::string name = nameOf(what);
  const auto look = items[putAt(make(name, v, {}, {{"part", 0}}), where)].look;
  const int many = partsOf(what, v);
  if (many == 1) return 0.0;
  std::vector<double> shares;
  if (what == What::Window) shares.push_back(dice.random() < 0.45 ? dice.uniform(0.2, 1.0) : 0.0);
  else if (rolls(what, v)) {
    const int up = dice.weighted({0.3, 0.15, 0.2, 0.35});
    putAt(make(name, v, look, {{"part", 1 + up}}), where);
    return LIFTS[static_cast<std::size_t>(up)];
  } else {                                        // closed, ajar, half open or wide open
    const double ajar = dice.uniform(0.15, 0.38), half = dice.uniform(0.42, 0.8), open = dice.uniform(0.85, 1.0);
    shares.push_back(dice.choices({0.0, ajar, half, open}, {0.25, 0.2, 0.2, 0.35}));
  }
  if (many == 3) {                                // a pair: the other as far, closed, or its own way
    const double own = shares[0] * dice.uniform(0.3, 1.0);
    shares.push_back(dice.choice({shares[0], 0.0, own}));
    if (what == What::Door && shares[1] < shares[0]) std::swap(shares[0], shares[1]);      // of a stable door the top opens first
  }
  for (std::size_t n = 0; n < shares.size(); n++) {
    const int part = static_cast<int>(n) + 1;
    putAt(make(name, v, look, {{"part", part}}), opened(where, what, v, part, shares[n]));
  }
  return sum(shares, [](double x) { return x; }) / static_cast<double>(shares.size());
}

/** Whether a doorway inside has a door, on which side its hinge is and how far it stands open. */
std::optional<Leaf> Room::innerDoor(const Doorway& d) {
  const auto jobOf = [&](int k) -> const std::string& { return place.areas[static_cast<std::size_t>(walls[static_cast<std::size_t>(k)].area)].job; };
  const auto oftenOf = [](const std::string& job) { return job == "bathroom" ? 1.0 : job == "office" ? 0.75 : job == "kitchen" ? 0.55 : job == "store" ? 0.4 : -1.0; };
  double often = 0.3;                             // to a corridor
  std::size_t which = 0;
  bool bath = false;
  for (std::size_t n = d.sides.size(); n-- > 0;) {
    if (oftenOf(jobOf(d.sides[n])) >= 0) { which = n; often = oftenOf(jobOf(d.sides[n])); }
    bath |= jobOf(d.sides[n]) == "bathroom";
  }
  if (d.sides.size() < 2 || dice.random() >= often) return {};
  if (jobOf(d.sides[which]) == "bathroom") which = which == 0 ? 1 : which == 1 ? 0 : d.sides.size() + 1 - which;      // it opens outwards, there is no space inside
  const Wall& w = walls[static_cast<std::size_t>(d.sides[which])];
  const double x = alongOf(w, d.at);
  const auto posts = split(w);
  const auto beside = [&](int way) {              // how much wall there is next to it
    double end = w.length / 2 - way * x;
    for (const auto& h : w.holes) if (way * (h.x - x) > 0.1) end = std::min(end, way * (h.x - x) - h.wide / 2);
    for (const double s : posts) if (way * (s - x) > 0) end = std::min(end, way * (s - x) - GAP / 2);
    return end - d.wide / 2;
  };
  const int less = beside(1) < beside(-1) ? 1 : -1, way = dice.random() > 0.75 ? -less : less;
  const double most = beside(way) > 0.98 ? 162 : beside(way) > 0.08 ? 93 : 82;
  const double ajar = dice.uniform(14, 36), half = dice.uniform(40, 76), open = dice.uniform(78, most);
  const double angle = dice.choices({0.0, ajar, half, open}, {0.2, 0.2, 0.25, 0.35});
  const int variant = bath ? dice.choice({5, 5, 0, 1, 2, 4, 6}) : dice.choice({0, 1, 2, 3, 4, 6});
  return Leaf{w.number, x + way * (d.wide / 2 - 0.034), way, angle, variant};
}

/** out: how far the frame stands out from the wall. */
void Room::hangDoor(const Doorway& d, double out) {
  const Leaf& leaf = *d.leaf;
  constexpr double LONG = 0.87;
  double a = radians(leaf.way * leaf.angle);
  const double c = std::cos(a), s = std::sin(a);
  putAt(make("Door leaf", leaf.variant, {}, {{"hand", -leaf.way}}), both(onWall(leaf.wall, leaf.hinge, 0, out), {c, -s, 0, 0, s, c, 0, 0, 0, 0, 1, 0}));
  if (leaf.angle <= 90) return;
  a = radians(leaf.angle);                        // nothing behind it either
  const double far = -LONG * std::cos(a) + 0.1;
  keepClear(leaf.wall, leaf.hinge + leaf.way * far / 2, 0, far, d.high + 0.1, LONG * std::sin(a) + 0.12);
}

void Room::doorway(int k, double x, double w, double h, int v, double open) {
  door = {k, x, w};
  Place m = onWall(k, x, 0, 0.5);
  entry = {m[3], m[7]};
  m = onWall(k, x, 0, -FACE - 2.5);
  doorstep = {m[3], m[7]};                        // a place in front of the door, outside
  keepClear(k, x, 0, w + 0.14, h + 0.12, 0.95);
  if (v == 5) keepClear(k, x - 0.75, 0, 1.9, h + 0.25, 0.2);             // the barn door slides along its rail
  dayThrough(k, x, w, h, open, rolls(What::Door, v));
}

void Room::bigDoorway(int k, double x, double w, double h, int v, double open) {
  keepClear(k, x, 0, w + 0.2, h, open > 0.2 ? 0.8 : 0.45);
  keepClear(k, x, h - 0.1, w + 0.2, 0.5, v == 2 ? 2.1 : 0.4);
  dayThrough(k, x, w, h, open, true);
}

/** An open door lets in light like a window does. */
void Room::dayThrough(int k, double x, double w, double h, double open, bool rolled) {
  doors.push_back(wayAt(onWall(k, x, h / 2), {w, h}));
  if (open <= 0.1) return;
  const double part = rolled ? open : 1.0;
  const Place m = onWall(k, x, h * part / 2);
  windows.push_back(wayAt(m, {rolled ? w : w * std::sin(open * PI / 2), h * part}));
  windowWalls.push_back(walls[static_cast<std::size_t>(k)].side);
  ways.push_back(wayAt(m, {w, h * part}));
}

void Room::glazed(int k, double x, double z, double w, double h, int v, double open) {
  windows.push_back(wayAt(onWall(k, x, z + h / 2), {w, h}));
  windowWalls.push_back(walls[static_cast<std::size_t>(k)].side);
  if (open != 0) ways.push_back(windows.back());
  putAt(make("Window sill", {}, {}, {{"width", rounded(w + 0.12, 3)}}), onWall(k, x, z + 0.0015));       // just above the bricks, or both would show
  if (v != SMALL_WINDOW && dice.random() < (open != 0 ? 0.2 : 0.55)) {
    const double drop = rounded(h * dice.choice({0.35, 0.6, 0.85}), 3);
    putAt(make("Blinds", {}, {}, {{"width", rounded(w + 0.06, 3)}, {"drop", drop}}), onWall(k, x, z + h + 0.03));
  }
  keepClear(k, x, z - 0.06, w + 0.32, h + 0.2, 0.2);
}

}  // namespace maker
