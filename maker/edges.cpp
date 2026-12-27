// The edges of a plot: fences, walls, hedges and other buildings, and the gate.
#include "plots.h"
#include "yard.h"

namespace maker {
namespace {

enum Fences { BOARDS, PICKETS, SLATS, OLD_BOARDS, SHEETS, PALISADE, RAILINGS, MESH, PANELS, STONES, TALL_SLATS, BARS };      // as in roofs.h
constexpr std::array<double, 12> TALL = {1.85, 0, 1.75, 1.7, 1.93, 2.05, 1.55, 2.0, 1.9, 0, 2.05, 1.85};      // 0: a low one
constexpr std::array<std::array<int, 2>, 12> GATES = {{{0, 0}, {4, 0}, {0, 0}, {4, 0}, {2, 1}, {1, 1}, {1, 1}, {3, 1}, {2, 3}, {4, 0}, {2, 1}, {3, 1}}};      // which gate and posts go with a fence
double tallOf(int v, double otherwise) { const double t = TALL[static_cast<std::size_t>(v)]; return t != 0 ? t : otherwise; }

/** What a wall has above it under a ridge. */
std::vector<std::array<double, 4>> topsOf(const RoofShape& shape, int quarters, int side, double low, double up) {
  if (shape.kind == Roofing::Flat || (side + quarters) % 2 == 0) return {};
  const double half = (up - low) / 2, centre = (shape.high - shape.low) / 2;
  const double a = rounded(rise(shape, shape.low + (centre - half)), 5), b = rounded(rise(shape, shape.low + centre), 5);
  return {{rounded(-half, 5), 0.0, std::max(a, 0.0), b}, {0.0, rounded(half, 5), b, std::max(a, 0.0)}};
}

}  // namespace

/** What a stretch of edge is made of. */
Plot::Kind Plot::kind(const std::vector<Kind>& but, bool front) {
  using Is = Kind::Of;
  std::vector<Kind> different;
  for (const auto& one : but) if (std::none_of(different.begin(), different.end(), [&](const Kind& o) { return o.same(one); })) different.push_back(one);
  if (different.size() >= 3) {                    // no more than three kinds on a plot
    std::vector<Kind> left;
    for (const auto& one : but) if (!(front && one.of == Is::Neighbour)) left.push_back(one);
    return dice.choice(left);
  }
  Kind one{};
  for (int k = 0; k < 20; k++) {
    switch (dice.weighted({6, 3, 1.2, 0.7, 0.5, front ? 0 : 1.1, 4 * garden.share})) {
      case 0: {
        const int v = dice.choice({0, 2, 3, 4, 5, 6, 7, 8, 10, 11});       // all but the low ones
        const int top = v == SHEETS || v == PANELS ? dice.choice({-1, -1, 0, 1}) : v == PALISADE ? dice.choice({-1, -1, -1, 0}) : dice.choice({-1});
        one = {Is::Fence, v, full / tallOf(v, 1), top};
        break;
      }
      case 1: {
        const int v = dice.range(7), top = dice.choice({-1, -1, -1, 0, 1});
        one = {Is::Wall, v, full, top};
        break;
      }
      case 2: {                                   // with a fence on it, or just low
        const int v = dice.range(7), fence = dice.choice({-1, int{RAILINGS}, int{SLATS}, int{BARS}});
        one = {Is::Wall, v, low, -1, fence};
        break;
      }
      case 3: one = {Is::Fence, STONES, low / 1.36}; break;
      case 4: one = {Is::Fence, PICKETS, low / 1.13}; break;
      case 5: {
        const int v = dice.range(6);
        one = {Is::Neighbour, v, dice.choice(HEIGHTS) + 0.1};
        break;
      }
      default: {                                  // trimmed, or gone wild
        int v = dice.range(3);
        if (garden.overgrown() || (garden.kept == Garden::Kept::LivedIn && dice.random() < 0.4)) v += 3;
        one = {Is::Hedge, v, dice.choice({full, full, low + 0.1})};
      }
    }
    if (std::none_of(but.begin(), but.end(), [&](const Kind& o) { return o.alike(one); })) break;
  }
  one.look = room.newLook();
  one.id = ++kinds;
  return one;
}

void Plot::edges() {
  const auto [x0, y0, x1, y1] = box;
  full = dice.uniform(1.75, 2.1); low = dice.uniform(0.8, 1.05);           // all edges of a plot have one of two heights
  const Kind usual = kind({}, true);
  std::vector<Kind> sides, used = {usual};
  for (int side = 0; side < 4; side++) {          // one kind on most of them, and others
    const Kind own = dice.random() < 0.45 ? usual : kind(used, side == 2);
    used.push_back(own);
    sides.push_back(own);
  }
  if (std::all_of(sides.begin(), sides.end(), [&](const Kind& one) { return one.id == usual.id; })) {
    const Kind other = kind(used);                // it is thrown before the side it is for
    sides[static_cast<std::size_t>(dice.choice({0, 1, 3}))] = other;
  }
  const auto post = [](const Kind& one) { return one.of == Kind::Of::Hedge ? 0.0 : 0.1; };             // room for one, which a hedge has not
  for (int side = 0; side < 4; side++) {
    const Kind own = sides[static_cast<std::size_t>(side)];
    const double line = std::array{y1, x1, y0, x0}[static_cast<std::size_t>(side)];
    const double a = side % 2 ? y0 + 0.24 : x0, b = side % 2 ? y1 - 0.24 : x1;                         // these end just short of the corners
    if (side == 2) {
      hangGate(own);
      stretch(side, line, a, gate - wide / 2 - 0.14, own);
      stretch(side, line, gate + wide / 2 + 0.14, b, own);
    } else if (dice.random() < 0.25 && b - a > 9) {                        // it changes on the way
      const double cut = dice.uniform(a + 3.5, b - 3.5);
      stretch(side, line, a, cut - post(own), own);
      used.push_back(kind(used));
      const Kind next = used.back();
      stretch(side, line, cut + post(next), b, next);
    } else stretch(side, line, a, b, own);
  }
}

/** Lengths of fence in a row, and its last post. */
void Plot::panels(int side, double line, double a, double b, int v, std::int64_t look, double tall, double z, bool topping) {
  const int many = std::max(1, static_cast<int>(whole((b - a) / PANEL)));
  const double each = (b - a) / many;
  const bool first = side == 0 || side == 3;      // do they start at a?
  const bool old = !topping && (v == OLD_BOARDS || v == PICKETS || v == BOARDS || v == MESH);
  for (int n = 0; n < many + !topping; n++) {
    const double spot = first ? a + (n + 0.5) * each : b - (n + 0.5) * each;
    auto one = room.make(topping ? "Fence top" : "Fence", v, look, topping ? Value::Dict{} : Value::Dict{{"part", int{n == many}}});
    const double lean = old && z == LEVEL ? dice.uniform(-1.8, 1.8) : 0.0;
    const Spot at = along(side, line, spot);
    room.putAt(std::move(one), matrix(at[0], at[1], z, turnOf(side), {each / PANEL, 1, tall}, lean));
  }
}

void Plot::stretch(int side, double line, double a, double b, const Kind& kind) {
  using Is = Kind::Of;
  const auto [what, v, tall, top, fence, look, _] = kind;
  if (b - a < 0.25) return;
  const int way = side < 2 ? 1 : -1;              // outwards
  double near = 0.1, high = tall;
  if (what == Is::Fence) {
    panels(side, line, a, b, v, look, tall);
    high = tallOf(v, 1.1) * tall;
    near = v == STONES ? 0.25 : 0.08;
  } else if (what == Is::Wall) {
    const Spot at = along(side, line, (a + b) / 2);
    room.cutToSize("Yard wall", v, look, matrix(at[0], at[1], LEVEL, turnOf(side)), {{"width", rounded(b - a, 4)}, {"height", rounded(tall, 4)}});
    near = 0.19;
    if (fence >= 0) panels(side, line, a + 0.05, b - 0.05, fence, look, (full - tall - 0.05) / tallOf(fence, 1), LEVEL + tall + 0.05);      // between it and the coping there is a little space for the posts
  } else if (what == Is::Hedge) {
    hedge(side, line, a, b, v, look, tall);
    return;
  } else {
    neighbours.insert(side);
    const double deep = dice.uniform(4, 6), other = line + way * deep, p = std::min(line, other), q = std::max(line, other);
    Face face = building(outward(side % 2 == 0 ? Box{a, p, b, q} : Box{p, a, q, b}), v, look, tall, quarter(side + 2 - quarters));
    struct Thing { const char* name; double low, up; };
    for (const auto& one : {Thing{"Outside vent", 0, 0}, Thing{"Air conditioner", 1.2, 2.0}, Thing{"Wall cable", 1.3, 1.7}})
      if (dice.random() < 0.7) somewhere(room, {&face}, one.name, one.low, one.up);
    solidFaces.push_back({side, line, a, b, 0.0, std::move(face)});
    return;
  }
  if (top >= 0) {
    const auto own = room.newLook();
    panels(side, line, a, b, top, own, 1.0, what == Is::Wall ? LEVEL + tall + 0.09 : LEVEL + high, true);
  }
  if ((high > 1.5 && what == Is::Wall) || (what == Is::Fence && (v == BOARDS || v == PANELS || v == TALL_SLATS))) {
    Face face;
    face.side = quarter(side + 2 - quarters);     // the way it faces, in the room
    face.way = face.side < 2 ? 1 : -1;
    const auto n = static_cast<std::size_t>(face.side % 2);
    const Spot p = turned(along(side, line - way * near, a), quarters), q = turned(along(side, line - way * near, b), quarters);
    face.line = p[1 - n];
    face.ends = {std::min(p[n], q[n]), std::max(p[n], q[n])};
    solidFaces.push_back({side, line, a, b, near, std::move(face)});
  }
}

/** A block, in the room's own directions. Returns its face on the side that is seen. solid: is there no way in? */
Face Plot::building(const Box& b, int v, std::int64_t look, double high, int seen, const std::vector<Opened>& holes, const Building& roof, bool solid) {
  const Box flat = turnedBox(b, -roof.quarters);
  const RoofShape shape = {roof.slope != 0 ? Roofing::Gable : Roofing::Flat, roof.slope, flat[1], flat[3]};
  for (const auto& edge : outline({b}, 0).edges) {
    const int side = edge.side;
    const bool level = side % 2 == 0;
    const double low_ = level ? edge.a : edge.a + 0.1, up = level ? edge.b : edge.b - 0.1, middle = (low_ + up) / 2;
    const auto n = static_cast<std::size_t>(side);
    const int way = side < 2 ? 1 : -1, c = std::array{1, 0, -1, 0}[n], s = std::array{0, -1, 0, 1}[n];
    const double x = level ? middle : edge.line - way * 0.22, y = level ? edge.line - way * 0.22 : middle;
    std::vector<Box> cuts;
    for (const auto& h : holes) if (h.side == side) cuts.push_back({rounded((h.spot - middle) * (side == 0 || side == 3 ? 1 : -1) - h.wide / 2, 5), rounded(h.z + 0.06, 5), h.wide, h.tall});
    const int corner = level ? 1 : 2;
    room.cutToSize("Outer wall", v, look, {double(c), double(-s), 0, x, double(s), double(c), 0, y, 0, 0, 1, -0.06}, {{"width", rounded(up - low_, 5)}, {"height", rounded(high + 0.06, 5)},
      {"corners", std::array<int, 2>{corner, corner}}, {"holes", Value(cuts)}, {"tops", Value(topsOf(shape, roof.quarters, side, low_, up))}});
  }
  const auto [parts, edges] = outline({flat}, roof.over);
  const double c = roof.quarters ? 0 : 1, s = roof.quarters ? 1 : 0;
  room.cutToSize("Roof", roof.cover, look, {c, roof.quarters ? -1.0 : 0.0, 0, 0, s, c, 0, 0, 0, 0, 1, high}, {{"shape", shapeValue(shape)}, {"parts", Value(parts)}, {"edges", edgesValue(edges)}, {"over", roof.over}});
  if (solid) room.blocks.push_back({b[0], b[1], -1, b[2], b[3], high + 0.2});
  const auto n = static_cast<std::size_t>(seen % 2);
  Face face;
  face.side = seen; face.line = b[static_cast<std::size_t>(3 - seen)]; face.way = seen < 2 ? 1 : -1; face.ends = {b[n], b[n + 2]};
  return face;
}

void Plot::hangGate(const Kind& kind) {
  using Is = Kind::Of;
  const double y = box[1];
  const int v = kind.v;
  const double out = kind.fence >= 0 ? full : kind.of == Is::Wall || kind.of == Is::Hedge ? kind.tall : tallOf(v, 1.2) * kind.tall;
  const bool fence = kind.of == Is::Fence;
  const int leaf = fence ? GATES[static_cast<std::size_t>(v)][0] : dice.choice({0, 1, 1, 2, 3}), post = fence ? GATES[static_cast<std::size_t>(v)][1] : v == 0 || v == 4 ? 2 : 3;
  const double high = (out < low + 0.2 ? low + 0.15 : full) / 1.85;
  const auto own = room.newLook();
  for (const int way : {-1, 1}) room.putAt(room.make("Gate post", post, post == 0 || post == 2 ? kind.look : own), matrix(gate + way * (wide / 2 + (post == 2 ? 0.2 : 0.08)), y, LEVEL, 0, {1, 1, high * 0.96}));
  if (drive && dice.random() < 0.3) {             // it slides along behind the fence
    const int shape = dice.range(2);
    const double half = dice.uniform(0.3, 0.7), open = dice.choice({0.0, half, 1.0});
    std::vector<int> free;
    if (gate - box[0] > 1.5 * wide + 0.4) free.push_back(-1);
    if (box[2] - gate > 1.5 * wide + 0.4) free.push_back(1);
    if (free.empty()) free.push_back(0);
    const int way = dice.choice(free);
    room.putAt(room.make("Sliding gate", shape), matrix(gate + way * open * (wide - 0.1), y + 0.32, LEVEL, 180));
    if (way && open != 0) {
      const double end = gate + way * 1.5 * wide;
      taken.push_back({std::min(gate, end), y, std::max(gate, end), y + 0.6});
    }
    return;
  }
  const double ajar = dice.uniform(12, 40), half = dice.uniform(40, 85), open = dice.uniform(85, 100);
  std::vector<double> shares = {dice.choices({0.0, ajar, half, open}, {0.2, 0.2, 0.25, 0.35})};
  if (drive) {
    const double less = shares[0] * dice.uniform(0.5, 1);
    shares.push_back(dice.choice({shares[0], 0.0, less}));
    dice.shuffle(shares);
  }
  const double each = (wide - 0.06) / static_cast<double>(shares.size()) / LEAF;
  auto first = room.make("Gate", leaf);
  const auto look = first.look;
  for (std::size_t n = 0; n < shares.size(); n++) {                        // hinged left and right, opening inwards
    const double x = n == 0 ? gate - wide / 2 + 0.02 : gate + wide / 2 - 0.02, turn = n == 0 ? shares[n] : 180 - shares[n];
    room.putAt(n == 0 ? std::move(first) : room.make("Gate", leaf, look), matrix(x, y, LEVEL, turn, {each, 1, high}));
  }
}

}  // namespace maker
