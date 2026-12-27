// The building from outside: its roof with the windows in it, and the outer walls.
#include "plots.h"
#include "room.h"
#include "yard.h"

namespace maker {
namespace {

constexpr std::array<double, 7> COVERS = {0.15, 0.15, 0.045, 0.036, 0.1, 0.06, 0.06};      // how thick the roof is with each cover

/** The hole for a window in the roof: its edges end inside the boards of the shaft, or both would show in one place. */
Box behindBoards(const Box& b) { return {b[0] - 0.01, b[1] - 0.01, b[2] + 0.01, b[3] + 0.01}; }

std::vector<Box> allTurned(const std::vector<Box>& boxes, int quarters) {
  std::vector<Box> out;
  for (const auto& b : boxes) out.push_back(turnedBox(b, quarters));
  return out;
}

}  // namespace

/** Its shape, how many quarters it is turned, what lies on it: see roofs.h. */
void Room::roofShape() {
  const auto kind = dice.choices({Roofing::Flat, Roofing::Lean, Roofing::Gable}, {0.25, 0.3, 0.45});
  const bool wider = wide >= deep;                // the ridge usually runs the long way
  int turns = dice.choice({0, 2});
  const bool other = kind != Roofing::Flat && dice.random() < 0.15;
  turns += wider == other;
  const Box b = turnedBox({-wide / 2 - FACE, -deep / 2 - FACE, wide / 2 + FACE, deep / 2 + FACE}, -turns);
  double steep = kind == Roofing::Flat ? dice.uniform(0, 0) : kind == Roofing::Lean ? dice.uniform(5, 12) : dice.uniform(14, 32);
  if (b[3] - b[1] > 7) steep *= 7 / (b[3] - b[1]);                         // or it would get very high
  const int from = kind == Roofing::Flat ? 0 : 2, to = kind == Roofing::Flat ? 1 : kind == Roofing::Lean && steep < 9 ? 3 : 6;
  std::vector<int> covers;
  for (int n = from; n <= to; n++) if (!usedOf("Roof")[static_cast<std::size_t>(n)]) covers.push_back(n);
  roofed = {kind, std::tan(radians(steep)), b[1], b[3]};
  quarters = quarter(turns);
  cover = dice.choice(covers);
}

/** Where there are windows in the roof, over the main room. */
void Room::lookUp() {
  if (dice.random() > 0.45) return;
  const int v = pick("Skylight");
  const double tall = dice.uniform(0.7, 1.2), across = dice.uniform(0.55, 0.9);
  const Box main = least(roomsOf(place.areas[0]), [](const Box& r) { return -((r[2] - r[0]) * (r[3] - r[1])); });
  const auto [x0, y0, x1, y1] = turnedBox(main, -quarters);
  auto stops = allTurned(place.stubs, -quarters);
  for (const auto& p : place.pillars) stops.push_back(turnedBox({p[0], p[1], p[0], p[1]}, -quarters));
  std::optional<double> y;
  const auto many = static_cast<std::size_t>(dice.choice({1, 1, 2, 2, 3}));
  for (int k = 0; k < 60; k++) {
    if (skylights.size() == many || x1 - x0 < across + 1 || y1 - y0 < tall + 1) break;
    const double x = dice.uniform(x0 + 0.45 + across / 2, x1 - 0.45 - across / 2);
    const double at = y ? *y : dice.uniform(y0 + 0.45 + tall / 2, y1 - 0.45 - tall / 2);       // they stand in a row
    const Box box = {x - across / 2, at - tall / 2, x + across / 2, at + tall / 2};
    if ((roofed.kind == Roofing::Gable && std::fabs(at - (roofed.low + roofed.high) / 2) < tall / 2 + 0.25) || std::max(rise(roofed, box[1]), rise(roofed, box[3])) > 1.0) continue;
    if (std::any_of(stops.begin(), stops.end(), [&](const Box& b) { return box[0] < b[2] + 0.3 && box[2] > b[0] - 0.3 && box[1] < b[3] + 0.3 && box[3] > b[1] - 0.3; })
        || std::any_of(skylights.begin(), skylights.end(), [&](const Skylight& f) { return std::fabs(x - (f.box[0] + f.box[2]) / 2) < across + 0.4; })) continue;
    y = at;
    skylights.push_back({box, v, v == 3 && dice.random() < 0.5 ? dice.uniform(0.3, 1.0) : 0.0});
  }
}

void Room::putSkylights() {
  const auto look = newLook();
  for (const auto& [box, v, open] : skylights) {
    const auto [x0, y0, x1, y1] = box;
    const int up = roofed.kind == Roofing::Gable && y0 + y1 > roofed.low + roofed.high ? -1 : 1;       // the way the roof rises
    const double low = rise(roofed, up > 0 ? y0 : y1), far = rise(roofed, up > 0 ? y1 : y0);
    const Spot a = turned({0, static_cast<double>(up)}, quarters), b = turned({static_cast<double>(-up), 0}, quarters), at = turned({(x0 + x1) / 2, (y0 + y1) / 2}, quarters);
    cutToSize("Skylight", v, look, {a[0] + 0.0, b[0] + 0.0, 0, at[0], a[1] + 0.0, b[1] + 0.0, 0, at[1], 0, 0, 1, high},
      {{"long", rounded(y1 - y0, 5)}, {"wide", rounded(x1 - x0, 5)}, {"low", rounded(EAVES + low, 5)}, {"high", rounded(EAVES + far, 5)}, {"top", COVERS[static_cast<std::size_t>(cover)]}, {"much", open}});
    const auto [p, q, r, s] = turnedBox(box, quarters);
    block({p, q, high - 0.35, r, s, high + 3});   // no lamp hangs under it
    windows.push_back({{(p + r) / 2, (q + s) / 2, high + 0.06}, {0, 0}, {r - p, s - q}, true});
  }
}

/** The roof with its gutters, chimney and vents. */
std::vector<std::pair<std::size_t, double>> Room::roof(const std::vector<Box>& rooms, std::vector<Face>& faces) {
  const double base = high + EAVES;
  const int c = std::array{1, 0, -1, 0}[static_cast<std::size_t>(quarters)], s = std::array{0, 1, 0, -1}[static_cast<std::size_t>(quarters)];
  const auto where = [&](double x = 0, double y = 0, double z = 0) -> Place {
    return {double(c), double(-s), 0, c * x - s * y, double(s), double(c), 0, s * x + c * y, 0, 0, 1, base + z};
  };
  const bool level = roofed.kind == Roofing::Flat, gable = roofed.kind == Roofing::Gable;
  const double over = level ? dice.uniform(0.1, 0.25) : dice.uniform(0.2, 0.42);
  const auto [pieces_, edges] = outline(allTurned(rooms, -quarters), FACE + over);
  std::vector<Box> holes, sheets;
  for (const auto& one : skylights) holes.push_back(behindBoards(one.box));
  for (const auto& p : pieces_) append(sheets, around(p, holes));
  cutToSize("Roof", cover, newLook(), where(), {{"shape", shapeValue(roofed)}, {"parts", Value(sheets)}, {"edges", edgesValue(edges)}, {"over", over}});

  putSkylights();
  std::vector<std::array<double, 5>> runs, pipes;
  std::vector<std::pair<std::size_t, double>> found;
  const double centre = (roofed.low + roofed.high) / 2;
  for (const auto& [side, line, a, b, moreA, moreB] : edges) {
    const bool down = (side == 2 && (roofed.kind == Roofing::Lean || line < centre)) || (side == 0 && gable && line > centre);
    const int way = side == 0 ? 1 : -1;
    const double on = side == 0 ? line - over : line + over;
    if (!(down || (level && side % 2 == 0)) || b - a < 1.2) continue;
    const double z = rise(roofed, line);
    std::size_t n = 0;
    for (;; n++) {                                // which wall is under it
      if (n == faces.size()) throw std::runtime_error("no wall under the gutter");
      const Face& f = faces[n];
      const auto flat = static_cast<std::size_t>(f.side % 2);
      const auto on_ = [&](double x) { const double t = turned({x, on}, quarters)[flat]; return f.ends[0] - 1.0 < t && t < f.ends[1] + 1.0; };
      if ((f.side + quarters) % 4 == side && std::fabs(turned(flat ? Spot{f.line, 0} : Spot{0, f.line}, -quarters)[1] - on) < 0.01 && on_(a) && on_(b)) break;
    }
    Face& face = faces[n];
    const auto spots = dice.sample(std::vector<double>{a + over + 0.3, b - over - 0.3}, 2);
    for (std::size_t k = 0; k < (b - a < 7 || level ? 1U : 2U); k++) for (const double off : {0.0, 0.25, 0.5, 0.8, 1.2}) {
      const double x = spots[k] + (spots[k] < (a + b) / 2 ? off : -off), along = turned({x, on}, quarters)[static_cast<std::size_t>(face.side % 2)];
      if (!freeOn(face, along - 0.12, along + 0.12, 0, 2.5)) continue;
      face.taken.push_back({along - 0.13, along + 0.13, 0, 9});
      pipes.push_back({x, line, double(way), z, on});
      found.emplace_back(n, along);
      break;
    }
    if (down) runs.push_back({a + 0.02, b - 0.02, line, double(way), z});
  }
  if (!pipes.empty() || !runs.empty()) {
    const int v = pick("Gutter");
    cutToSize("Gutter", v, newLook(), where(), {{"runs", Value(runs)}, {"pipes", Value(pipes)}, {"ground", -base - 0.012}});
  }

  double most = -1e9;
  for (const auto& p : pieces_) for (const double y : {p[1], p[3], std::min(std::max(centre, p[1]), p[3])}) most = std::max(most, rise(roofed, y));
  top = base + most + 0.25;
  std::vector<Triple> stands;                     // what is on it
  for (const auto& one : skylights) stands.push_back({(one.box[0] + one.box[2]) / 2, (one.box[1] + one.box[3]) / 2, 0.75});
  const auto onRoof = [&](double half, double lowest) -> std::optional<Triple> {
    for (int k = 0; k < 40; k++) {
      const auto [x0, y0, x1, y1] = dice.choice(pieces_);
      const Spot xs = {x0 + over + half + 0.3, x1 - over - half - 0.3}, ys = {y0 + over + half + 0.3, y1 - over - half - 0.3};
      const std::optional<double> x = xs[0] < xs[1] ? std::optional(dice.uniform(xs[0], xs[1])) : std::nullopt;
      const std::optional<double> y = ys[0] < ys[1] ? std::optional(dice.uniform(ys[0], ys[1])) : std::nullopt;
      if (!x || !y || rise(roofed, *y) < lowest || (gable && std::fabs(*y - centre) < half + 0.1)) continue;
      if (!std::all_of(stands.begin(), stands.end(), [&](const Triple& t) { return hypot(*x - t[0], *y - t[1]) > half + t[2] + 0.3; })) continue;
      stands.push_back({*x, *y, half});
      return Triple{*x, *y, rise(roofed, *y)};
    }
    return {};
  };
  if (dice.random() < 0.55) {
    const int v = pick("Chimney");
    const double half = v == 0 || v == 2 ? 0.31 : 0.1, sunk = level ? 0.0 : half * roofed.slope + 0.03;
    if (const auto at = onRoof(half + 0.05, sunk)) {                       // from inside the loft to well above the ridge
      const double up = gable ? std::max(rise(roofed, centre) - (*at)[2] + 0.35, 0.8) : dice.uniform(0.7, 1.1);
      cutToSize("Chimney", v, newLook(), where((*at)[0], (*at)[1], (*at)[2] + (level ? 0.16 : 0.05)), {{"down", level ? 0.12 : sunk + 0.05}, {"up", up}});
      top = std::max(top, base + (*at)[2] + up + 0.5);
    }
  }
  for (int k = dice.choice({1, 2, 2, 3}); k > 0; k--) {
    const int v = pick("Roof vent");
    if (const auto at = onRoof(0.25, level ? 0.0 : 0.2 * roofed.slope + 0.06)) putAt(make("Roof vent", v), where((*at)[0], (*at)[1], (*at)[2] + (level ? 0.16 : 0.055)));
  }

  for (const auto& [x0, y0, x1, y1] : outline(allTurned(rooms, -quarters), FACE).parts) {      // the loft, for cameras: in steps
    const int many = level ? 1 : static_cast<int>(std::ceil((y1 - y0) / 0.5));
    for (int n = 0; n < many; n++) {
      const double low = y0 + (y1 - y0) * n / many, up = y0 + (y1 - y0) * (n + 1) / many;
      const auto [a, b, d, e] = turnedBox({x0, low, x1, up}, quarters);
      blocks.push_back({a, b, high, d, e, base + 0.17 + std::max(rise(roofed, low), rise(roofed, up))});
    }
  }
  return found;
}

/** The outer walls, the ground and the roof, around whatever shape the rooms make together. */
void Room::skin() {
  std::vector<Box> rooms;
  for (const auto& a : place.areas) append(rooms, roomsOf(a));
  const auto edges = outline(rooms, FACE).edges;
  const int v = pick("Outer wall");
  const auto look = newLook();
  const int style = dice.choice({0, 1, 1, 2, 2, 3});
  std::vector<Face> faces;                        // for what hangs on them
  for (const auto& edge : edges) {
    const int side = edge.side;
    const double line = edge.line, a = edge.a, b = edge.b;
    const bool level = side == BACK || side == FRONT, forward = side == BACK || side == LEFT;
    const double low = level ? a - SKIN * edge.moreA : a + SKIN * !edge.moreA, up = level ? b + SKIN * edge.moreB : b - SKIN * !edge.moreB;      // these go on into the corners, the others end at them
    const double centre = (low + up) / 2, turn = radians(turnOf(side)), c = std::cos(turn), s = std::sin(turn);
    const int way = side == BACK || side == RIGHT ? 1 : -1;
    const double base = line - way * FACE, x = level ? centre : base, y = level ? base : centre;
    Face face;
    face.side = side; face.line = line; face.way = way; face.ends = {a, b}; face.inner = {edge.moreA, edge.moreB};
    std::vector<Box> holes;
    std::vector<Triple> out;                      // looking around one gets out by any door, also one that is hardly open
    for (const auto& w : walls) {
      if (w.side != side || !w.outer || std::fabs(w.line - base) > 0.01) continue;
      for (const auto& h : w.holes) {
        const double spot = spotOf(w, h.x);
        if (h.what == What::Opening || !(a < spot && spot < b)) continue;
        const double along = (spot - centre) * (forward ? 1 : -1);
        holes.push_back({rounded(along - h.wide / 2, 5), rounded(h.low + 0.06, 5), h.wide, h.tall});
        double open = 0;
        for (const auto& m : much) if (m.wall == w.number && m.x == h.x) open = m.much;
        face.holes.push_back({spot, h.low, h.wide, h.tall, h.what, h.which, open});
        if (h.what != What::Window) out.push_back({spot - h.wide / 2, spot + h.wide / 2, h.tall});
      }
    }
    const std::array<int, 2> ends = forward ? std::array<int, 2>{!edge.moreA, !edge.moreB} : std::array<int, 2>{!edge.moreB, !edge.moreA};
    const auto above = [&](double spot) { return rise(roofed, turned(level ? Spot{spot, line} : Spot{line, spot}, -quarters)[1]); };      // how much higher the wall goes on there
    std::vector<double> cuts = {low, up};
    if (roofed.kind == Roofing::Gable && (side + quarters) % 2) {          // the ridge comes out here
      const double ridge = turned({0, (roofed.low + roofed.high) / 2}, quarters)[static_cast<std::size_t>(side % 2)];
      if (low + 0.01 < ridge && ridge < up - 0.01) cuts = {low, ridge, up};
    }
    std::vector<std::array<double, 4>> tops;
    for (std::size_t n = 0; n + 1 < cuts.size(); n++) {
      const double p = cuts[n], q = cuts[n + 1];
      std::array<double, 4> one = forward ? std::array{p - centre, q - centre, above(p), above(q)} : std::array{centre - q, centre - p, above(q), above(p)};
      for (double& d : one) d = rounded(d, 5);
      if (std::max(one[2], one[3]) > 0.001) tops.push_back(one);
    }
    cutToSize("Outer wall", v, look, {c, -s, 0, x, s, c, 0, y, 0, 0, 1, -0.06}, {{"width", up - low}, {"height", high + EAVES + 0.06}, {"holes", Value(holes)},
      {"corners", std::array<int, 2>{ends[0] * (level ? 1 : 2), ends[1] * (level ? 1 : 2)}}, {"tops", Value(tops)}, {"style", style}});
    faces.push_back(std::move(face));

    const double near = std::min(base, line), far = std::max(base, line);
    const auto add = [&](double p, double q, double z0, double z1) { blocks.push_back(level ? Block{p, near, z0, q, far, z1} : Block{near, p, z0, far, q, z1}); };
    double from = a;
    for (const auto& [p, q, h] : sorted(out)) { add(from, p, -1, high); add(p, q, h, high); from = q; }
    add(from, b, -1, high);
    const double i = base + way * (THICK - 0.02), j = base + way * (THICK + 0.02), k = std::min(i, j), l = std::max(i, j);
    between.emplace_back(arrow(side, way), level ? Block{a - 0.3, k, -0.2, b + 0.3, l, high + 0.2} : Block{k, a - 0.3, -0.2, l, b + 0.3, high + 0.2});
  }
  const auto garage = chooseAnnex(*this, faces);
  const auto pipes = roof(rooms, faces);
  dressWalls(*this, faces, pipes);
  Plot(*this, faces, rooms, garage);
  for (const auto& [x0, y0, x1, y1] : rooms) inner.push_back({x0 - THICK, y0 - THICK, x1 + THICK, y1 + THICK});
  if (!set_yard(fast, plot.data(), inner.front().data(), static_cast<int>(inner.size()))) throw std::runtime_error("too many rooms for one building");
}

}  // namespace maker
