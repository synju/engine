// What grows on a plot: how much of it is garden, how well that is kept, and where everything goes.
#include "plots.h"
#include "yard.h"

namespace maker {
namespace {

using Names = std::vector<std::string>;

/** Is it in there? */
bool within(const Box& b, const Box& area) { return area[0] <= b[0] && area[1] <= b[1] && area[2] >= b[2] && area[3] >= b[3]; }
/** Do these not touch? */
bool apart(const Box& p, const Box& q) { return p[0] >= q[2] || p[2] <= q[0] || p[1] >= q[3] || p[3] <= q[1]; }
double farFrom(double x, double y, const Box& b) { return hypot(std::max({b[0] - x, 0.0, x - b[2]}), std::max({b[1] - y, 0.0, y - b[3]})); }
double sizeOf(const Box& b) { return (b[2] - b[0]) * (b[3] - b[1]); }
Box about(double x, double y, double reach) { return {x - reach, y - reach, x + reach, y + reach}; }
std::vector<int> upTo(int n) { std::vector<int> out; for (int k = 0; k < n; k++) out.push_back(k); return out; }

double nearLine(double x, double y, const std::array<double, 4>& wire) {
  const auto [a, b, c, d] = wire;
  const double p = c - a, q = d - b, t = std::max(0.0, std::min(1.0, ((x - a) * p + (y - b) * q) / (p * p + q * q + 1e-9)));
  return dist(Spot{x, y}, Spot{a + p * t, b + q * t});
}

/** Where along an edge something fits: from, to. */
template <class Good> std::vector<Spot> runs(double low, double high, Good good) {
  constexpr double STEP = 0.2;
  std::vector<Spot> found;
  std::optional<double> start;
  for (double at = low; at < high + STEP; at += STEP) {
    const bool fits = at + STEP <= high && good(at, at + STEP);
    if (fits && !start) start = at;
    if (!fits && start) { found.push_back({*start, at}); start.reset(); }
  }
  return found;
}

}  // namespace

/** A workshop is more often a bare yard. */
void Plot::chooseGarden() {
  const double part = dice.uniform(0.2, 0.55), most = dice.uniform(0.7, 1.0);
  garden.share = dice.choices({0.0, part, most}, {0.4, 0.34, 0.26});
  if (room.wish.garden == "bare") garden.share = 0;
  else if (room.wish.garden == "part") garden.share = part;
  else if (room.wish.garden == "garden") garden.share = most;
  using Is = Garden::Kept;
  const auto& clutter = room.wish.clutter;
  garden.kept = dice.choices({Is::Neat, Is::LivedIn, Is::Overgrown}, clutter == "tidy" ? std::vector<double>{0.7, 0.3, 0} : clutter == "messy" ? std::vector<double>{0, 0.45, 0.55} : std::vector<double>{0.35, 0.4, 0.25});
  const auto& asked = room.wish.upkeep;
  if (asked == "neat") garden.kept = Is::Neat;
  else if (asked == "lived-in" || asked == "lived in") garden.kept = Is::LivedIn;
  else if (asked == "overgrown") garden.kept = Is::Overgrown;
  else if (!asked.empty()) throw std::runtime_error("no such upkeep: " + asked);
  garden.all = garden.share > 0.65;
  for (int k = 0; k < 5; k++) garden.looks.push_back(room.newLook());
}

// ---------------------------------------------------------------- ground

/** Which parts of the plot are grass. */
void Plot::lawns() {
  if (garden.all) { garden.lawns = {box}; return; }
  if (garden.share == 0) return;
  const auto [x0, y0, x1, y1] = box;
  const auto [a, b, c, d] = house;
  const double gap = dice.choice({0.0, 0.7, 1.1});                         // a strip of the yard may run along the building
  std::vector<Box> parts;
  for (const Box& p : {Box{x0, y0, x1, b - gap}, Box{x0, d + gap, x1, y1}, Box{x0, b - gap, a - gap, d + gap}, Box{c + gap, b - gap, x1, d + gap}})
    if (p[2] - p[0] > 1.5 && p[3] - p[1] > 1.5) parts.push_back(p);
  double want = garden.share * sum(parts, sizeOf);
  dice.shuffle(parts);
  std::vector<std::pair<double, Box>> order;
  for (const auto& p : parts) order.emplace_back(-sizeOf(p) * dice.uniform(0.5, 1.5), p);
  std::stable_sort(order.begin(), order.end(), [](const auto& p, const auto& q) { return p.first < q.first; });
  for (const auto& [_, p] : order) {
    if (want <= 1) break;
    garden.lawns.push_back(p);
    want -= sizeOf(p);
  }
}

/** Along the edges and against the walls. */
void Plot::beds(std::vector<Face>& faces) {
  if (garden.share == 0) return;
  const auto [x0, y0, x1, y1] = box;
  const auto clear = [&](const Box& b) { return std::all_of(garden.beds.begin(), garden.beds.end(), [&](const auto& bed) { return apart(b, bed.box); }); };
  for (int side = 0; side < 4; side++) {
    if (dice.random() > 0.35 + 0.4 * garden.share) continue;
    const bool level = side % 2 == 0;
    const double line = side == 0 ? y1 : side == 1 ? x1 : side == 2 ? y0 : x0;
    const double deep = dice.uniform(0.6, 1.15), other = line + (side < 2 ? -1 : 1) * deep, near = std::min(line, other), far = std::max(line, other);
    const auto at = [&](double p, double q) { return level ? Box{p, near, q, far} : Box{near, p, far, q}; };
    for (auto [p, q] : runs(level ? x0 : y0, level ? x1 : y1, [&](double from, double to) { return isFree(at(from, to), -0.1) && clear(at(from, to)); })) {
      if (q - p < 1.6) continue;
      const double length_ = dice.random() < 0.6 ? (q - p) * dice.uniform(0.4, 1.0) : q - p;
      p = dice.uniform(p, q - length_);
      garden.beds.push_back({at(p, p + length_), side});
      taken.push_back(at(p, p + length_));
    }
  }
  for (auto& face : faces) {                      // against the building, under the windows
    if (dice.random() > 0.25 + 0.45 * garden.share) continue;
    const double deep = dice.uniform(0.45, 0.65), other = face.line + face.way * deep, near = std::min(face.line, other), far = std::max(face.line, other);
    const auto at = [&](double p, double q) { return inward(face.side % 2 == 0 ? Box{p, near, q, far} : Box{near, p, far, q}); };
    auto open = ways;
    append(open, drives);
    if (garage) open.push_back(garage->box);
    const auto good = [&](double p, double q) {
      return freeOn(face, p, q, 0, 0.55) && std::all_of(open.begin(), open.end(), [&](const Box& b) { return apart(at(p, q), b); }) && clear(at(p, q));
    };
    for (const auto& [p, q] : runs(face.ends[0], face.ends[1], good)) if (q - p > 1.0 && dice.random() < 0.75) {
      garden.beds.push_back({at(p, q), (face.side + quarters) % 4 ^ 2});   // its back is to the wall
      face.taken.push_back({p, q, 0, 0.12});
    }
  }
}

/** Paved, against the building, to sit on. */
void Plot::patio() {
  if (dice.random() > 0.3 + 0.6 * garden.share || garden.share == 0) return;
  const auto [a, b, c, d] = house;
  std::vector<Box> others;
  for (const auto& t : taken) if (std::find(margin.begin(), margin.end(), t) == margin.end()) others.push_back(t);
  std::optional<Box> behind, front;               // rather not on the side of the street
  for (int k = 0; k < 30; k++) {
    const int side = dice.range(4);
    const double across = dice.uniform(2.8, 4.5), deep = dice.uniform(2.4, 3.4), from = side % 2 == 0 ? a : b, to = side % 2 == 0 ? c : d;
    const double at = dice.uniform(from, std::max(to - across, from + 0.1));
    const Box one = side == 0 ? Box{at, d, at + across, d + deep} : side == 1 ? Box{c, at, c + deep, at + across} : side == 2 ? Box{at, b - deep, at + across, b} : Box{a - deep, at, a, at + across};
    if (!isFree(one, 0.4, others)) continue;
    auto& kept = side == 2 ? front : behind;
    if (!kept) kept = one;
  }
  garden.patio = behind ? behind : front;
}

/** Before the rest of the ground is laid. */
void Plot::gardenGround(std::vector<Face>& faces, const std::string& pathKind) {
  lawns();
  patio();
  beds(faces);
  if (garden.patio) lay(pathKind != "gravel" ? dice.choice(Names{pathKind, "slabs", "paving"}) : dice.choice(Names{"slabs", "paving"}), {*garden.patio});
  std::vector<Box> soil;
  for (const auto& bed : garden.beds) soil.push_back(bed.box);
  lay("soil", soil);
  lay("lawn", garden.lawns);
}

// ---------------------------------------------------------------- plants

void Plot::grow(const std::string& name, int v, double x, double y, double scale, std::optional<double> turn, std::optional<double> tall, std::optional<std::int64_t> look, double z) {
  const double a = scale * dice.uniform(0.92, 1.08), b = scale * dice.uniform(0.92, 1.08);
  if (!turn) turn = dice.uniform(0, 360);
  if (!look) look = dice.choice(garden.looks);
  if (!tall) tall = scale * dice.uniform(0.9, 1.12);
  room.putAt(room.make(name, v, look), matrix(x, y, z, *turn, {a, b, *tall}));
}

bool Plot::onLawn(double x, double y, double reach) const {
  return std::any_of(garden.lawns.begin(), garden.lawns.end(), [&](const Box& b) { return within(about(x, y, reach), b); });
}
double Plot::fromWalls(double x, double y) const {
  double far = 1e9;
  for (const auto& b : built) far = std::min(far, farFrom(x, y, b));
  return far;
}
double Plot::reachOf(const char* name, int v) const {
  const Part& p = room.partOf(name, v);
  return std::max({std::fabs(p.low[0]), std::fabs(p.low[1]), std::fabs(p.high[0]), std::fabs(p.high[1])});
}

/** Nowhere near enough to the building for a branch to go in, nor in a wire. */
void Plot::trees() {
  const auto [x0, y0, x1, y1] = box;
  const double space = (x1 - x0) * (y1 - y0) - sum(built, sizeOf);
  const int many = garden.share == 0 ? dice.choice({0, 0, 0, 1}) : static_cast<int>(whole(garden.share * space / 75 + dice.uniform(0, 1.6)));
  const auto kinds_ = dice.sample(upTo(9), 4);
  std::vector<Triple> stood;
  for (int n = 0; n < std::min(many, 6); n++) for (int k = 0; k < 60; k++) {
    const int v = dice.random() < 0.8 ? dice.choice(kinds_) : dice.choice({2, 5, 7});                  // large ones too, or those that need little space
    const double scale = dice.uniform(0.7, 1.15), reach = reachOf("Tree", v) * scale * 1.05;
    const double x = dice.uniform(x0 + 0.7, x1 - 0.7), y = dice.uniform(y0 + 0.7, y1 - 0.7);
    if (fromWalls(x, y) < reach + 0.15 || !isFree(about(x, y, 0.35), 0.3)) continue;
    if (garden.share != 0 && !onLawn(x, y, 0.3) && dice.random() < 0.85) continue;
    if (std::any_of(stood.begin(), stood.end(), [&](const Triple& t) { return dist(Spot{x, y}, Spot{t[0], t[1]}) < 0.7 * (reach + t[2]); })) continue;
    if (std::any_of(neighbours.begin(), neighbours.end(), [&, x0 = x0, y0 = y0, x1 = x1, y1 = y1](int side) { return (side == 0 ? y1 - y : side == 1 ? x1 - x : side == 2 ? y - y0 : x - x0) < reach + 0.1; })) continue;
    if (room.partOf("Tree", v).high[2] * scale > 2.6 && std::any_of(wires.begin(), wires.end(), [&](const auto& w) { return nearLine(x, y, w) < reach + 0.2; })) continue;
    if (std::any_of(masts.begin(), masts.end(), [&](const Spot& p) { return dist(Spot{x, y}, p) < reach + 0.3; })) continue;
    grow("Tree", v, x, y, scale);
    stood.push_back({x, y, reach});
    taken.push_back(about(x, y, 0.35));
    if ((!garden.neat() && (v <= 3 || v == 8)) || dice.random() < 0.25) for (int i = dice.choice({1, 2, 3}); i > 0; i--) {
      const double a = dice.uniform(0, 6.3), r = reach * dice.uniform(0, 0.8);
      leaves(x + r * std::cos(a), y + r * std::sin(a));
    }
    break;
  }
}

void Plot::leaves(double x, double y) {
  const int v = dice.range(4);
  const double r = room.partOf("Fallen leaves", v).high[0] * 1.1;
  if (isFree(about(x, y, r), 0.1, {}) && fromWalls(x, y) > r) grow("Fallen leaves", v, x, y, 1, {}, {}, {}, LEVEL + (onLawn(x, y) ? garden.by(0.03, 0.05, 0.085) * 0.6 : 0.001));
}

/** Low ones in front, taller behind. */
void Plot::fillBeds() {
  for (const auto& bed : garden.beds) {
    const auto [a, b, c, d] = bed.box;
    const bool level = bed.back % 2 == 0, up = bed.back < 2;
    const auto sorts = dice.sample(upTo(10), static_cast<std::size_t>(dice.choice({1, 2, 3})));
    std::map<int, std::int64_t> own;
    for (const int v : sorts) own[v] = dice.choice(garden.looks);
    const double along_ = level ? c - a : d - b, deep = level ? d - b : c - a;
    const auto at = [&, a = a, b = b](double u, double w) -> Spot {        // u: along it, w: from its front to its back, 0 to 1
      if (!up) w = 1 - w;
      return level ? Spot{a + u, b + w * deep} : Spot{a + w * deep, b + u};
    };
    const bool shrub = deep > 0.75 && dice.choice({0, 0, 1});
    std::vector<Spot> bushes_;
    for (double u = 0.6; shrub && u < along_ - 0.6;) {
      const int v = dice.range(9);
      const Part& part = room.partOf("Bush", v);
      const double reach = std::max(part.high[0], part.high[1]), scale = std::min(dice.uniform(0.6, 0.95), deep * 0.62 / reach);
      const Spot on = at(u, 0.55);
      const double tall = scale * dice.uniform(1, 1.25);
      grow("Bush", v, on[0], on[1], scale, {}, tall);
      bushes_.push_back({u, reach * scale});
      u += dice.uniform(1.3, 2.6);
    }
    const auto small = [](int v) { return v == 6 || v == 7 || v == 9; };
    const int rows = std::max(1, static_cast<int>(whole((deep - 0.15) / 0.36)));
    for (int row = 0; row < rows; row++) {
      double u = 0.2 + dice.uniform(0, 0.15);
      int v = sorts[static_cast<std::size_t>(row) % sorts.size()];
      while (u < along_ - 0.18) {
        if (dice.random() < 0.18) v = dice.choice(sorts);                  // in groups
        if (std::all_of(bushes_.begin(), bushes_.end(), [&](const Spot& s) { return std::fabs(u - s[0]) > s[1] * 0.75; }) && dice.random() < (garden.neat() ? 0.93 : 0.7)) {
          const double size_ = dice.uniform(0.7, 1.0) * (small(v) ? 0.75 : 1);
          const Spot on = at(u, (row + 0.5) / rows * 0.9 + 0.04 + dice.uniform(-0.04, 0.04));
          grow("Flowers", v, on[0], on[1], size_, {}, {}, own[v]);
        }
        u += dice.uniform(0.27, 0.42) * (small(v) ? 1.35 : 1);
      }
    }
    for (int k = static_cast<int>(along_ * garden.by(0.1, 1, 3)); k > 0; k--) {
      const int v = dice.range(10);
      const double u = dice.uniform(0.1, along_ - 0.1), w = dice.uniform(0.1, 0.9);
      const Spot on = at(u, w);
      grow("Weed", v, on[0], on[1], dice.uniform(0.6, 1.1));
    }
  }
}

void Plot::seats() {
  if (garden.patio) {
    const auto [a, b, c, d] = *garden.patio;
    const int v = std::min(c - a, d - b) > 2.5 ? dice.choice({1, 2, 2, 0}) : 2;
    const int side = dice.choice({0, 90});
    grow("Garden table", v, (a + c) / 2, (b + d) / 2, 1.0, side + dice.uniform(-6, 6), 1.0);
    taken.push_back(*garden.patio);
    for (const auto& [x, y] : {Spot{a + 0.35, b + 0.35}, Spot{c - 0.35, b + 0.35}, Spot{a + 0.35, d - 0.35}, Spot{c - 0.35, d - 0.35}}) if (dice.random() < 0.5 && fromWalls(x, y) > 0.32) {
      const int plant_ = dice.range(8);
      grow("Potted plant", plant_, x, y, dice.uniform(0.8, 1.05));
    }
  } else if (garden.share > 0.4 && dice.random() < 0.4) {
    const int v = dice.choice({0, 0, 1});
    standOn("Garden table", {.v = v, .near = 0.0});
  }
}

void Plot::bushes() {
  const auto [x0, y0, x1, y1] = box;
  int many = static_cast<int>(whole(garden.share * dice.uniform(1, 6) * (garden.overgrown() ? 1.5 : 1)));
  const int more = dice.choice({0, 1, 2});        // thrown in any case
  if (garden.overgrown()) many += more;
  for (; many > 0; many--) {
    const int v = dice.range(9);
    const double scale = dice.uniform(0.65, 1.1), reach = reachOf("Bush", v) * scale * 1.05;
    for (int k = 0; k < 30; k++) {
      double x = dice.uniform(x0 + reach, x1 - reach), y = dice.uniform(y0 + reach, y1 - reach);
      if (dice.random() < 0.75) {                 // against the edge
        const Spot at = dice.choice({Spot{x0 + reach + 0.15, y}, Spot{x1 - reach - 0.15, y}, Spot{x, y0 + reach + 0.15}, Spot{x, y1 - reach - 0.15}});
        x = at[0]; y = at[1];
      }
      const Box b = about(x, y, reach);
      if (!isFree(b) || !(onLawn(x, y) || garden.overgrown())) continue;
      grow("Bush", v, x, y, scale);
      taken.push_back(b);
      break;
    }
  }
}

/** Climbers, and pots beside the doors. */
void Plot::onWalls(std::vector<Face>& faces) {
  const double lots = garden.share + garden.by(0.0, 0.15, 0.55);
  const auto sorts = dice.sample(upTo(6), 2);
  std::vector<Face*> all;
  for (auto& f : faces) all.push_back(&f);
  for (int k = static_cast<int>(lots * dice.uniform(0, 4) + 0.3); k > 0; k--) {
    const int v = dice.choice(sorts);
    somewhere(room, all, "Climber", 0, 0, {v, true}, 12);
  }
  for (auto& one : solidFaces) for (int k = static_cast<int>(lots * dice.uniform(0, 2.5) + 0.2); k > 0; k--) {
    const int v = neighbours.contains(one.side) ? dice.choice({0, 1, 2, 3, 4, 5}) : dice.choice({0, 2, 5});
    somewhere(room, {&one.face}, "Climber", 0, 0, {v, true}, 6);
  }
  for (auto& face : faces) {
    const auto holes = face.holes;
    for (const auto& h : holes) if (h.what == What::Door && dice.random() < 0.25 + 0.5 * garden.share) {
      const int v = dice.range(8);
      for (const int way : dice.choice({std::vector<int>{-1, 1}, std::vector<int>{1}, std::vector<int>{-1}})) hangOn(room, face, "Potted plant", h.middle + way * (h.wide / 2 + dice.uniform(0.38, 0.5)), 0, {v, true});
    }
  }
}

/** What nobody planted: weeds at the foot of walls and edges and in cracks, long grass where nobody mows. */
void Plot::wild(std::vector<Face>& faces) {
  const auto [x0, y0, x1, y1] = box;
  const double lots = garden.by(0.12, 0.6, 1.6);
  const auto own = dice.sample(garden.looks, 3);
  const auto one = [&](double x, double y, double upright) {
    if (dice.random() < 0.35) {
      const int v = dice.range(8);
      grow("Long grass", v, x, y, dice.uniform(0.35, 0.9) * std::min(1.0, 0.6 + 0.3 * lots), {}, {}, own[0]);
    } else {
      const int v = dice.random() < upright ? dice.choice({3, 4, 7, 8}) : dice.choice({0, 1, 2, 5, 6, 9});
      grow("Weed", v, x, y, dice.uniform(0.55, 1.15), {}, {}, own[1]);
    }
  };
  for (const auto& face : faces) for (int k = static_cast<int>((face.ends[1] - face.ends[0]) * lots * 0.7); k > 0; k--) {
    const double p = dice.uniform(face.ends[0], face.ends[1]), out = face.line + face.way * dice.uniform(0.04, 0.2);
    if (!freeOn(face, p - 0.12, p + 0.12, 0, 0.5, 0.0)) continue;
    const Spot at = turned(along(face.side, out, p), -quarters);
    if (std::all_of(ways.begin(), ways.end(), [&](const Box& w) { return farFrom(at[0], at[1], w) > 0.15; })) one(at[0], at[1], 0.15);
  }
  for (int k = static_cast<int>(2 * (x1 - x0 + y1 - y0) * lots * 1.1); k > 0; k--) {                   // along the edges
    const double x = dice.uniform(x0, x1), y = dice.uniform(y0, y1), off = std::fabs(dice.gauss(0, 0.18)) + 0.17;
    const Spot at = dice.choice({Spot{x0 + off, y}, Spot{x1 - off, y}, Spot{x, y0 + off}, Spot{x, y1 - off}});
    if (isFree(about(at[0], at[1], 0.08), 0.12)) one(at[0], at[1], lots > 0.5 ? 0.35 : 0.05);
  }
  auto buildings = margin;
  append(buildings, built);
  for (int k = static_cast<int>((x1 - x0) * (y1 - y0) * lots * 0.13); k > 0; k--) {                    // and anywhere else, rarely where one walks
    const double x = dice.uniform(x0, x1), y = dice.uniform(y0, y1);
    const bool shy = dice.random() < 0.9;
    if (isFree(about(x, y, 0.1), 0.2, shy ? taken : buildings)) one(x, y, onLawn(x, y) && lots > 1 ? 0.25 : 0.0);
  }
  if (garden.neat()) return;
  const bool lived = !garden.overgrown();         // patches of long grass on the lawn
  const double grass = sum(garden.lawns, sizeOf);
  std::vector<Triple> spots;
  for (int k = 0; k < 6; k++) spots.push_back({dice.uniform(x0, x1), dice.uniform(y0, y1), dice.uniform(0.6, 2.2)});
  for (int k = std::min(static_cast<int>(grass * (lived ? 0.35 : 2.0)), 420); k > 0; k--) {
    double x, y;
    if (dice.random() < 0.7) {
      const Triple s = dice.choice(spots);
      x = dice.gauss(s[0], s[2]); y = dice.gauss(s[1], s[2]);
    } else { x = dice.uniform(x0, x1); y = dice.uniform(y0, y1); }
    if (!onLawn(x, y, 0.05) || !isFree(about(x, y, 0.1))) continue;
    const int v = dice.range(8);
    grow("Long grass", v, x, y, dice.uniform(0.5, 1.0) * (lived ? 0.7 : 1.0), {}, {}, own[2]);
  }
}

/** Everything but the trees, after the things on the plot. */
void Plot::plant(std::vector<Face>& faces) {
  fillBeds();
  bushes();
  onWalls(faces);
  wild(faces);
  auto others = outline(rooms, 0.12).parts;
  append(others, ways);
  append(others, drives);
  for (const auto& bed : garden.beds) others.push_back(bed.box);
  if (garden.patio) others.push_back(*garden.patio);
  append(others, built);
  if (shed) others.push_back(shed->box);
  room.lawnTall = garden.by(0.03, 0.05, 0.085);
  for (const auto& lawn : garden.lawns) {
    for (const auto& p : around(lawn, others)) if (p[2] - p[0] > 0.02 && p[3] - p[1] > 0.02) room.lawn.push_back(outward(p));
    others.push_back(lawn);
  }
}

/** An edge that grows. */
void Plot::hedge(int side, double line, double a, double b, int v, std::int64_t look, double tall) {
  constexpr double LONG = 1.5, HIGH = 1.2;        // as in plants.py: of one piece
  const int many = std::max(1, static_cast<int>(whole((b - a) / LONG)));
  for (int n = 0; n < many; n++) {
    const Spot at = along(side, line, a + (n + 0.5) * (b - a) / many);
    const int turn = (side % 2 ? 90 : 0) + dice.choice({0, 180});
    room.putAt(room.make("Hedge", v, look), matrix(at[0], at[1], LEVEL, turn, {(b - a) / many / LONG, 1, tall / HIGH}));
  }
}

}  // namespace maker
