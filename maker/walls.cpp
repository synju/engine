// The walls of the rooms: which there are, the holes in them, and what is inside of them.
#include "room.h"

namespace maker {
namespace {

bool close(double a, double b) { return std::fabs(a - b) < 1e-6; }

/** What a wall is made of sticks out, up to some height; narrow things would hang free between the studs of some. */
struct Surface { double sticks = 0, flatAbove = 99, leastWide = 0; };
Surface surfaceOf(int v) {
  switch (v) {
    case 4: return {0.035, 1.06, 0};
    case 5: return {0.016, 1.55, 0};
    case 6: return {0.1, 99, 99};
    case 7: return {0.104, 99, 0.95};
    case 9: return {0.075, 99, 0.95};
    case 10: return {0.012, 0.09, 0};
    case 11: return {0.015, 1.29, 0};
    default: return {};
  }
}
/** How far its trims stand out. */
double outOf(const Wall& w) { return surfaceOf(w.surface).sticks + 0.022; }

Place flat(double x, double y, double z = 0) { return {1, 0, 0, x, 0, 1, 0, y, 0, 0, 1, z}; }

/** The box behind part of the face of a wall. */
Block body(const Wall& w, double a, double b, double z0, double z1, double thick = THICK) {
  const double other = w.line + (w.side == BACK || w.side == RIGHT ? 1 : -1) * thick, c = std::min(w.line, other), d = std::max(w.line, other);
  return w.side == BACK || w.side == FRONT ? Block{a, c, z0, b, d, z1} : Block{c, a, z0, d, b, z1};
}

}  // namespace

int Room::wall(int side, double line, double a, double b, int area, bool outer) {
  Wall w;
  w.side = side; w.line = line; w.ends = {a, b}; w.length = b - a; w.area = area; w.outer = outer;
  w.at = side == BACK || side == FRONT ? Spot{(a + b) / 2, line} : Spot{line, (a + b) / 2};
  w.number = static_cast<int>(walls.size());
  walls.push_back(std::move(w));
  return walls.back().number;
}

/** The walls around a room, going round a corner that is missing. */
void Room::wallsOf(int number) {
  Area& where = place.areas[static_cast<std::size_t>(number)];
  const auto [x0, y0, x1, y1] = where.box;
  struct Side { int side; double line, a, b; };
  for (auto [side, line, a, b] : {Side{BACK, y1, x0, x1}, Side{RIGHT, x1, y0, y1}, Side{FRONT, y0, x0, x1}, Side{LEFT, x0, y0, y1}}) {
    const bool level = side == BACK || side == FRONT;
    if (where.gap) {
      const Box& g = *where.gap;
      const double edge = level ? g[side == BACK ? 3 : 1] : g[side == RIGHT ? 2 : 0], from = level ? g[0] : g[1], to = level ? g[2] : g[3];
      if (close(edge, line)) { if (close(to, b)) b = from; else a = to; }
    }
    wall(side, line, a, b, number, close(std::fabs(line), (level ? deep : wide) / 2));
  }
  if (!where.gap) return;
  const Box g = *where.gap;
  const bool right = close(g[2], x1), up = close(g[3], y1);
  wall(up ? BACK : FRONT, up ? g[1] : g[3], g[0], g[2], number);
  const double a = g[1], b = g[3];                // ends a hair behind the face of the other
  wall(right ? RIGHT : LEFT, right ? g[0] : g[2], up ? a + 0.0015 : a, up ? b : b - 0.0015, number);
  where.corner = {right ? g[0] : g[2], up ? g[1] : g[3], right ? -1.0 : 1.0, up ? -1.0 : 1.0};
}

/** A wall into the room has a face on each side. */
void Room::addStubs() {
  for (const auto& [x0, y0, x1, y1] : place.stubs) {
    const bool upright = x1 - x0 < y1 - y0;
    for (const int k : {0, 1}) {
      if (upright) wall(k ? LEFT : RIGHT, k ? x1 : x0, y0, y1, 0);
      else wall(k ? FRONT : BACK, k ? y1 : y0, x0, x1, 0);
    }
  }
}

bool Room::isStub(const Wall& w) const {
  for (const auto& [x0, y0, x1, y1] : place.stubs) for (const bool upright : {true, false}) {
    if ((w.side % 2 == 1) != upright) continue;
    const Spot edges = upright ? Spot{x0, x1} : Spot{y0, y1}, ends = upright ? Spot{y0, y1} : Spot{x0, x1};
    for (const double edge : edges) if (close(w.line, edge) && close(w.ends[0], ends[0]) && close(w.ends[1], ends[1])) return true;
  }
  return false;
}

std::vector<double> Room::split(const Wall& w) const {
  const auto n = static_cast<std::size_t>(w.side % 2);
  std::vector<double> out;
  for (const auto& s : place.stubs) {
    const double at = (s[n] + s[n + 2]) / 2;
    if (std::min(std::fabs(s[1 - n] - w.line), std::fabs(s[3 - n] - w.line)) < 1e-6 && w.ends[0] < at && at < w.ends[1])
      out.push_back(alongOf(w, {(s[0] + s[2]) / 2, (s[1] + s[3]) / 2}));
  }
  return out;
}

bool Room::cut(int k, Spot size, double low, What what, int which, double edge) {
  Wall& w = walls[static_cast<std::size_t>(k)];
  const double most = w.length / 2 - size[0] / 2 - edge;
  if (most < 0) return false;
  const auto posts = split(w);
  for (int n = 0; n < 40; n++) {
    const double x = dice.uniform(-most, most);
    if (std::all_of(w.holes.begin(), w.holes.end(), [&](const Hole& h) { return std::fabs(x - h.x) > (size[0] + h.wide) / 2 + 0.45; })
        && std::all_of(posts.begin(), posts.end(), [&](double s) { return std::fabs(x - s) > size[0] / 2 + 0.25; })) {
      w.holes.push_back({x, low, size[0], size[1], what, which});
      return true;
    }
  }
  return false;
}

/** Puts so many in the longest free part of a wall, fewer if there is no space. */
bool Room::windowsIn(int k, int many, const std::vector<int>& kinds, double head, double edge) {
  Wall& w = walls[static_cast<std::size_t>(k)];
  std::vector<Spot> marks = {{-w.length / 2, -w.length / 2 + edge - 0.45}, {w.length / 2 - edge + 0.45, w.length / 2}};
  for (const auto& h : w.holes) marks.push_back({h.x - h.wide / 2, h.x + h.wide / 2});
  for (const double x : split(w)) marks.push_back({x + 0.2, x - 0.2});
  marks = sorted(marks);
  Spot most{-1e9, 0};
  for (std::size_t n = 0; n + 1 < marks.size(); n++) most = std::max(most, Spot{marks[n + 1][0] - marks[n][1], marks[n][1]});
  const auto [space, a] = most;
  for (const int v : kinds) {
    const auto [wide_, tall] = WINDOWS[static_cast<std::size_t>(v)];
    for (int n = many; n > 0; n--) {
      const double gap = (space - n * wide_) / (n + 1);
      if (gap < 0.45 - 1e-9) continue;
      for (int i = 0; i < n; i++) w.holes.push_back({a + gap + wide_ / 2 + i * (wide_ + gap), rounded(head - tall, 4), wide_, tall, What::Window, v});
      return true;
    }
  }
  return false;
}

/** The door, the big one if there is one, and the windows. */
void Room::openWalls() {
  const auto outerOf = [&](int area) {
    std::vector<int> out;
    for (const auto& w : walls) if (w.outer && w.area == area) out.push_back(w.number);
    return out;
  };
  int way = 0;                                    // where you come in
  for (std::size_t n = place.areas.size(); n-- > 0;) if (place.areas[n].job == "corridor") way = static_cast<int>(n);
  auto outer = outerOf(way);
  dice.shuffle(outer);
  if (way) std::stable_sort(outer.begin(), outer.end(), [&](int a, int b) { return walls[static_cast<std::size_t>(a)].length < walls[static_cast<std::size_t>(b)].length; });      // at its end, if one of them is outside
  if (std::none_of(outer.begin(), outer.end(), [&](int k) { return cut(k, DOOR, 0, What::Door, pick("Door"), 0.2); })) throw std::runtime_error("no wall with space for the door");

  double head = DOOR[1];                          // all windows have their tops on one line, that of the doors
  if (dice.random() < 0.5) {                      // the big one, for what does not fit through that
    auto free = outerOf(0);
    dice.shuffle(free);
    if (std::any_of(free.begin(), free.end(), [&](int k) { return cut(k, ROLLUP, 0, What::RollUp, pick("Roll-up door"), 0.3); })) head = std::max(head, ROLLUP[1]);
  }

  // A building has one kind of them, and a narrower one for where that does not fit. On a wall they are spaced evenly.
  const int usual = pick("Window", SMALL_WINDOW);
  std::vector<int> slim;
  for (const int n : {5, 6, 7}) if (n != usual) slim.push_back(n);
  const std::vector<int> kinds = {usual, dice.choice(slim)};
  const auto anyOf = [&](const std::vector<int>& on, const std::vector<int>& which, double edge = 0.35) {
    return std::any_of(on.begin(), on.end(), [&](int k) { return windowsIn(k, 1, which, head, edge); });
  };
  for (std::size_t n = 0; n < place.areas.size(); n++) {
    auto free = outerOf(static_cast<int>(n));
    if (n == 0) {
      const auto many = std::min(free.size(), static_cast<std::size_t>(dice.choice({1, 2, 2, 2, 3})));
      for (const int k : dice.sample(free, many)) windowsIn(k, walls[static_cast<std::size_t>(k)].length > 2.5 ? dice.choice({1, 1, 2}) : 1, kinds, head);
      continue;
    }
    dice.shuffle(free);
    if (place.areas[n].job == "bathroom") anyOf(free, {SMALL_WINDOW}, 0.15);         // small and high
    else if (!anyOf(free, kinds) && !anyOf(free, {6})) anyOf(free, {5});             // or it would be black in there by day
  }
  const bool some = std::any_of(walls.begin(), walls.end(), [](const Wall& w) { return std::any_of(w.holes.begin(), w.holes.end(), [](const Hole& h) { return h.what == What::Window; }); });
  if (!some) {
    std::vector<int> all;
    for (const auto& w : walls) if (w.outer) all.push_back(w.number);
    if (!anyOf(all, {usual}) && !anyOf(all, {6})) anyOf(all, {5});
  }
}

/** What each wall is covered with. */
void Room::surfaces() {
  const int usual = dice.choice({0, 1, 1, 2, 3, 4, 5, 8});
  set_room(fast, wide, deep, high, under, joists);
  for (std::size_t n = 0; n < place.areas.size(); n++) {
    Area& where = place.areas[n];
    const bool kitchen = where.job == "kitchen", bath = where.job == "bathroom";
    if (kitchen) where.surface = dice.choice({1, 3, 5, 11, 11, 11});
    else if (bath) where.surface = dice.choice({10, 10, 11, 11, 11, 5});
    else where.surface = n == 0 || dice.random() < 0.45 ? usual : dice.choice({0, 1, 1, 2, 3, 8, 8});
    std::vector<std::size_t> own, longer;
    for (std::size_t k = 0; k < walls.size(); k++) if (walls[k].area == static_cast<int>(n)) {
      walls[k].surface = where.surface;
      own.push_back(k);
      if (walls[k].length > 2) longer.push_back(k);
    }
    if (!kitchen && !bath && dice.random() < 0.65) {
      Wall& w = walls[dice.choice(longer.empty() ? own : longer)];
      const bool plain = w.length <= 2 || std::any_of(w.holes.begin(), w.holes.end(), [](const Hole& h) { return h.what != What::Window; });
      w.surface = plain ? dice.choice({0, 1, 2, 3, 8}) : dice.choice({0, 1, 2, 3, 6, 7, 8, 9});
    }
    where.walls = 0;
    for (const auto k : own) where.walls += std::uint64_t{1} << k;
  }
  for (const auto& w : walls) {
    const auto [sticks, flatAbove, leastWide] = surfaceOf(w.surface);
    const std::array<double, 7> row = {w.at[0], w.at[1], static_cast<double>(turnOf(w.side)), w.length, sticks, flatAbove, leastWide};
    if (add_wall(fast, row.data()) < 0) throw std::runtime_error("too many walls for one room");
  }
}

/** Corners that are not building, up to the middle of the wall. */
std::vector<Box> Room::gaps() const {
  auto voids = place.voids;
  for (const auto& a : place.areas) if (a.gap) voids.push_back(*a.gap);
  for (auto& v : voids) for (std::size_t n = 0; n < 4; n++) {
    const double half = (n % 2 ? deep : wide) / 2;
    v[n] = close(std::fabs(v[n]), half) ? v[n] + std::copysign(1.0, v[n]) : v[n] + (n < 2 ? THICK : -THICK);
  }
  return voids;
}

void Room::floors(int floor) {
  std::vector<std::pair<int, std::int64_t>> looks;
  for (std::size_t n = 0; n < place.areas.size(); n++) {
    const auto [x0, y0, x1, y1] = place.areas[n].box;
    const auto& job = place.areas[n].job;
    const int v = job == "kitchen" || job == "bathroom" ? dice.choice({9, 9, 7, 2}) : n == 0 || dice.random() < 0.4 ? floor : pick("Floor");
    const auto fresh = newLook();                 // thrown even if there is one already
    auto old = std::find_if(looks.begin(), looks.end(), [&](const auto& one) { return one.first == v; });
    if (old == looks.end()) old = looks.insert(looks.end(), {v, fresh});
    const double x = (x0 + x1) / 2, y = (y0 + y1) / 2;
    std::vector<Box> without;
    for (const auto& [a, b, c, d] : gaps()) without.push_back({a - x, b - y, c - x, d - y});
    cutToSize("Floor", v, old->second, flat(x, y), {{"width", x1 - x0 + 0.24}, {"depth", y1 - y0 + 0.24}, {"gaps", Value(without)}});
  }
}

/** What is inside a wall that has a room on its other side, or nothing at all. */
void Room::behind(const Wall& w) {
  struct Open { double at, wide, tall; bool shut; auto operator<=>(const Open&) const = default; };
  std::vector<Open> open;
  for (const auto& h : w.holes) if (h.what == What::Opening) {
    const auto& leaf = place.doorways[static_cast<std::size_t>(h.which)].leaf;
    open.push_back({spotOf(w, h.x), h.wide, h.tall, leaf && leaf->angle < 5});
  }
  open = sorted(open);
  std::vector<Triple> row;
  double low = w.ends[0];
  for (const auto& o : open) {
    row.push_back({low, o.at - o.wide / 2, 0.0});
    row.push_back({o.at - o.wide / 2, o.at + o.wide / 2, o.tall});
    low = o.at + o.wide / 2;
  }
  row.push_back({low, w.ends[1], 0.0});
  const Triple inward = arrow(w.side, w.side == FRONT || w.side == LEFT ? 1 : -1);
  for (const auto& [a, b, z] : row) {
    if (b - a <= 1e-6) continue;
    block(body(w, a, b, z, high));
    blocks.push_back(solids.back());
    hidden.emplace_back(inward, body(w, a, b, z == 0 ? z - 0.1 : z, high + 0.1, THICK + 0.01));
  }
  const int level = w.side % 2;
  const double centre = w.line + (w.side == BACK || w.side == RIGHT ? THICK : -THICK);
  std::vector<double> ends = {w.ends[0]};
  for (std::size_t n = 0; n + 1 < open.size(); n++) ends.push_back((open[n].at + open[n + 1].at) / 2);
  ends.push_back(w.ends[1]);
  for (std::size_t n = 0; n + 1 < ends.size(); n++) {                      // the same wall seen from the other room counts once
    const double a = ends[n], b = ends[n + 1];
    if (std::any_of(screens.begin(), screens.end(), [&](const Screen& s) { return s.flat == level && std::fabs(s.line - centre) < 0.01 && s.a - 0.01 <= a && b <= s.b + 0.01; })) continue;
    const Open o = open.empty() ? Open{0, 0, 0, true} : open[n];
    const double w_ = o.shut ? 0 : o.wide, h = o.shut ? 0 : o.tall;
    screens.push_back({level, centre, a, b, o.at - w_ / 2, o.at + w_ / 2, h});
  }
}

/** Around the doorways, over corners and the ends of walls, and pillars. */
void Room::trims() {
  const int trim = dice.range(4);
  auto look = newLook();
  for (const auto& d : place.doorways) {
    double most = d.sides.empty() ? 0.022 : 0;
    for (const int k : d.sides) most = std::max(most, outOf(walls[static_cast<std::size_t>(k)]));
    const double c = d.along ? 1 : 0, s = d.along ? 0 : 1;
    cutToSize("Opening", trim, look, {c, d.along ? 0.0 : -1.0, 0, d.at[0], s, c, 0, d.at[1], 0, 0, 1, 0}, {{"width", d.wide}, {"height", d.high}, {"depth", rounded(GAP + 2 * most, 4)}});
    if (d.leaf) hangDoor(d, most + 0.0025);
  }
  const auto post = [&](int v, double x, double y, double w, double t) { cutToSize("Post", v, look, flat(x, y), {{"width", w}, {"depth", t}, {"height", high + 0.02}}); };
  for (std::size_t n = 0; n < place.areas.size(); n++) {                   // the corner that sticks into the room
    if (!place.areas[n].gap) continue;
    const auto [x, y, sx, sy] = place.areas[n].corner;
    double far = 0;
    for (const auto& w : walls) if (w.area == static_cast<int>(n)) far = std::max(far, outOf(w));
    post(trim % 3, x + sx * (far - 0.05) / 2, y + sy * (far - 0.05) / 2, far + 0.05, far + 0.05);
  }
  std::vector<const Wall*> faces;
  for (const auto& w : walls) if (!w.outer && w.area == 0 && isStub(w)) faces.push_back(&w);
  for (std::size_t n = 0; n < place.stubs.size() && 2 * n + 1 < faces.size(); n++) {     // over its free end
    const auto [x0, y0, x1, y1] = place.stubs[n];
    const double thick = GAP + 2 * std::max(outOf(*faces[2 * n]), outOf(*faces[2 * n + 1]));
    const Box& b = place.areas[0].box;
    if (x1 - x0 < y1 - y0) post(trim % 3, (x0 + x1) / 2, std::fabs(y0 - b[1]) < 1e-6 ? y1 : y0, thick, 0.07);
    else post(trim % 3, std::fabs(x0 - b[0]) < 1e-6 ? x1 : x0, (y0 + y1) / 2, 0.07, thick);
  }
  const int kind = dice.range(1, 5);
  look = newLook();
  for (const auto& p : place.pillars) {
    const double x = p[0], y = p[1], thick = kind == 1 || kind == 2 ? std::min(p[2], 0.2) : kind == 4 ? std::max(p[2], 0.23) : p[2];
    post(kind, x, y, thick, thick);
    block({x - thick / 2, y - thick / 2, 0, x + thick / 2, y + thick / 2, high});
    blocks.push_back(solids.back());
  }
}

/** The place in a room that is furthest from its walls. */
Spot Room::openSpot(int number) const {
  const Area& where = place.areas[static_cast<std::size_t>(number)];
  const auto [x0, y0, x1, y1] = where.box;
  std::vector<Box> in;
  if (where.gap) in.push_back(*where.gap);
  append(in, place.stubs);
  for (const auto& p : place.pillars) in.push_back({p[0], p[1], p[0], p[1]});
  const Spot centre = {(x0 + x1) / 2, (y0 + y1) / 2};
  if (in.empty()) return centre;
  std::vector<Spot> spots;
  for (int a = 3; a < 14; a++) for (int b = 3; b < 14; b++) spots.push_back({x0 + (x1 - x0) * a / 16, y0 + (y1 - y0) * b / 16});
  return least(spots, [&](const Spot& s) {
    double space = std::min({s[0] - where.box[0], where.box[2] - s[0], s[1] - where.box[1], where.box[3] - s[1]});
    for (const auto& b : in) space = std::min(space, hypot(std::max({b[0] - s[0], 0.0, s[0] - b[2]}), std::max({b[1] - s[1], 0.0, s[1] - b[3]})));
    return -(space - 0.12 * dist(s, centre));
  });
}

/** Floors, ceiling, walls with a door and windows, and what is seen outside. */
void Room::shell() {
  const bool small = wish.size == "small", large = wish.size == "large";
  std::vector<double> often;
  for (const auto& one : LAYOUTS) often.push_back(one.often);
  const std::string drawn = LAYOUTS[dice.weighted(often)].name;
  const auto& all = widths();
  const double w0 = dice.choice(small ? std::vector<double>(all.begin(), all.begin() + 3) : large ? std::vector<double>(all.end() - 3, all.end()) : all);
  const double d0 = small ? dice.uniform(3.7, 4.2) : large ? dice.uniform(4.8, 5.4) : dice.uniform(3.7, 5.4);
  place = drawLayout(dice, wish.layout.empty() ? drawn : wish.layout, w0, d0, wish.size);
  wide = place.wide; deep = place.deep; high = dice.choice(HEIGHTS);
  for (std::size_t n = 0; n < place.areas.size(); n++) wallsOf(static_cast<int>(n));
  addStubs();
  for (std::size_t n = 0; n < place.doorways.size(); n++) {                // a hole in both walls
    Doorway& d = place.doorways[n];
    const auto on = static_cast<std::size_t>(d.along);
    for (auto& w : walls) if (w.side % 2 != d.along && std::fabs(w.line - d.at[on]) < GAP / 2 + 1e-6 && w.ends[0] < d.at[1 - on] && d.at[1 - on] < w.ends[1]) {
      w.holes.push_back({alongOf(w, d.at), 0, d.wide, d.high, What::Opening, static_cast<int>(n)});
      d.sides.push_back(w.number);
    }
  }

  const int floor = pick("Floor");
  std::vector<int> ceilings;
  for (int v = 0; v < parts.count("Ceiling"); v++) if (v != 5 || place.areas.size() == 1) ceilings.push_back(v);      // its few beams would miss the small rooms
  const int ceiling = dice.choice(ceilings);
  under = high - (ceiling == 4 ? 0.17 : ceiling == 5 ? 0.14 : ceiling == 3 ? 0.004 : 0);
  joists = ceiling == 4 || ceiling == 5 ? ceiling : 0;
  openWalls();
  for (auto& d : place.doorways) d.leaf = innerDoor(d);
  surfaces();
  floors(floor);
  roofShape();
  lookUp();
  const auto up = newLook();
  auto without = gaps();
  for (const auto& one : skylights) without.push_back(turnedBox({one.box[0] - 0.01, one.box[1] - 0.01, one.box[2] + 0.01, one.box[3] + 0.01}, quarters));
  cutToSize("Ceiling", ceiling, up, flat(0, 0, high), {{"width", wide + 0.24}, {"depth", deep + 0.24}, {"gaps", Value(without)}});

  std::map<int, std::int64_t> looks;
  for (const auto& w : walls) {
    const int k = w.number;
    std::vector<Box> cuts;
    for (const auto& h : w.holes) cuts.push_back({h.x - h.wide / 2, h.low, h.wide, h.tall});
    const auto look = looks.try_emplace(w.surface, newLook()).first->second;
    cutToSize("Walls", w.surface, look, onWall(k, 0, 0), {{"width", w.length}, {"height", high + 0.08}, {"holes", Value(cuts)}});
    for (const auto& h : w.holes) {
      if (h.what == What::Opening) {
        const auto& leaf = place.doorways[static_cast<std::size_t>(h.which)].leaf;
        keepClear(k, h.x, 0, h.wide + 0.12, h.tall + 0.1, leaf && leaf->wall == k ? 0.95 : 0.75);
        continue;
      }
      const double open = hangIn(h.what, h.which, onWall(k, h.x, h.low));
      much.push_back({k, h.x, open});
      if (h.what == What::Door) doorway(k, h.x, h.wide, h.tall, h.which, open);
      else if (h.what == What::RollUp) bigDoorway(k, h.x, h.wide, h.tall, h.which, open);
      else glazed(k, h.x, h.low, h.wide, h.tall, h.which, open);
    }
    if (!w.outer) behind(w);
  }
  skin();
  trims();
  auto voids = place.voids;                       // what is not part of the building
  for (const auto& a : place.areas) if (a.gap) voids.push_back(*a.gap);
  for (const auto& v : voids) block({v[0], v[1], -1, v[2], v[3], 9});
  middle = openSpot(0);
  enter(0);
}

}  // namespace maker
