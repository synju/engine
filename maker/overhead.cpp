// Power lines, lamps on posts and a washing line on a plot.
#include "plots.h"
#include "yard.h"

namespace maker {
namespace {

// Where wires are tied to each kind of pole, how far to the side and how high, and how far before its middle.
const std::array<std::vector<Spot>, 3> TIES = {{{{-0.62, 6.28}, {-0.22, 6.28}, {0.62, 6.28}}, {{-0.12, 6.35}, {0.12, 5.85}}, {{-0.5, 6.3}, {0.5, 6.3}}}};
constexpr std::array<double, 3> AHEAD = {0.11, 0.0, 0.0};
constexpr double OUT = 0.16;                      // from the wall to where a wire is tied

using Wire = std::array<double, 8>;               // from x, y, z to x, y, z, how far it hangs through, how thick

Triple bow(const Wire& w, double t) {
  return {w[0] + (w[3] - w[0]) * t, w[1] + (w[4] - w[1]) * t, w[2] + (w[5] - w[2]) * t - 4 * w[6] * t * (1 - t)};
}

}  // namespace

/** A line along one side, just outside, and from there a wire to the building. */
void Plot::power(std::vector<Face>& faces) {
  const auto [x0, y0, x1, y1] = box;
  std::vector<int> sides;
  for (int side = 0; side < 4; side++) if (!neighbours.contains(side)) sides.push_back(side);
  if (sides.empty() || dice.random() > 0.65) return;
  const int side = !neighbours.contains(2) && dice.random() < 0.5 ? 2 : dice.choice(sides);
  const bool level = side % 2 == 0;
  const double from = level ? x0 : y0, to = level ? x1 : y1;
  const int way = side < 2 ? 1 : -1;
  const double line = std::array{y1, x1, y0, x0}[static_cast<std::size_t>(side)] + way * dice.uniform(1.4, 2.4);
  const int v = room.pick("Power pole");
  const double apart = dice.uniform(15, 19);
  std::vector<double> spots;
  bool found = false;
  for (int n = 0; n < 30 && !found; n++) {        // not in front of the gate
    const double start = dice.uniform(from + 1, to - 1);
    spots.clear();
    for (int k = -2; k <= 2; k++) if (const double p = start + k * apart; from - BEYOND - 6 < p && p < to + BEYOND + 6) spots.push_back(p);
    found = side != 2 || std::all_of(spots.begin(), spots.end(), [&](double p) { return std::fabs(p - gate) > wide / 2 + 1.0; });
  }
  if (!found) return;
  const auto at = [&](double p) { return level ? Spot{p, line} : Spot{line, p}; };
  const auto look = room.newLook();
  std::vector<Wire> lines;
  masts.clear();
  for (const double p : spots) masts.push_back(at(p));
  for (const double p : spots) room.putAt(room.make("Power pole", v, look), matrix(at(p)[0], at(p)[1], LEVEL, level ? 90 : 0));      // its wires run along the edge
  const auto n = static_cast<std::size_t>(v);
  for (std::size_t k = 0; k + 1 < spots.size(); k++) {
    const double a = spots[k], b = spots[k + 1], sag = dice.uniform(0.35, 0.6);
    for (const auto& [x, z] : TIES.at(n)) {       // the same for every pole; along x it is turned a quarter
      const Spot p = level ? Spot{a + AHEAD[n], line + x} : Spot{line + x, a - AHEAD[n]}, q = level ? Spot{b + AHEAD[n], line + x} : Spot{line + x, b - AHEAD[n]};
      lines.push_back({p[0], p[1], z, q[0], q[1], z, sag, 0.008});
    }
  }
  // to the building, where nothing is in between
  struct Option { double far; Wire wire; Face* face; double spot, z; };
  std::vector<Option> options;
  for (auto& face : faces) for (int k = 0; k < 4; k++) {
    if (face.ends[1] - face.ends[0] < 1.4) continue;
    const double spot = dice.uniform(face.ends[0] + 0.4, face.ends[1] - 0.4), z = room.high - 0.32;
    const bool flat = face.side % 2 == 0;
    const Spot there = turned(along(face.side, face.line + face.way * OUT, spot), -quarters);
    const Spot near = at(least(spots, [&](double p) { return dist(at(p), there); }));
    const Wire wire = {near[0], near[1], 5.6, there[0], there[1], z, 0.02 * dist(near, there), 0.007};
    const Spot out = turned(flat ? Spot{0, double(face.way)} : Spot{double(face.way), 0}, -quarters);
    const double ahead = (wire[0] - wire[3]) * out[0] + (wire[1] - wire[4]) * out[1], far = dist(near, there);
    if (ahead < 0.35 * far || !freeOn(face, spot - 0.1, spot + 0.1, z - 0.5, z + 0.05)) continue;
    bool open = true;
    for (int t = 1; t < 39 && open; t++) open = clearAbove(bow(wire, t / 40.0), 0.12);
    if (open) options.push_back({far, wire, &face, spot, z});
  }
  if (!options.empty()) {
    const Option& one = least(options, [](const Option& o) { return o.far; });
    hangOn(room, *one.face, "Wire bracket", one.spot, one.z, {{}, false, true});
    lines.push_back(one.wire);
  }
  wires.clear();
  for (const auto& w : lines) wires.push_back({w[0], w[1], w[3], w[4]});
  if (!lines.empty()) {
    std::vector<Wire> done;
    for (const auto& w : lines) {
      const Spot p = turned({w[0], w[1]}, quarters), q = turned({w[3], w[4]}, quarters);
      Wire one = {p[0], p[1], w[2], q[0], q[1], w[5], w[6], w[7]};
      for (double& x : one) x = rounded(x, 4);
      done.push_back(one);
    }
    room.cutToSize("Wires", 0, 0, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}, {{"lines", Value(done)}});
  }
  room.top = std::max(room.top, 6.9);
}

/** Is there no building there? */
bool Plot::clearAbove(const Triple& spot, double reach) const {
  const Spot p = turned({spot[0], spot[1]}, quarters);
  return std::none_of(room.blocks.begin(), room.blocks.end(), [&](const Block& b) {
    return b[0] - reach < p[0] && p[0] < b[3] + reach && b[1] - reach < p[1] && p[1] < b[4] + reach && b[2] - reach < spot[2] && spot[2] < b[5] + reach;
  });
}

/** Lamps by the gate or the path, and a washing line in the open. */
void Plot::posts() {
  if (dice.random() < 0.45) {
    const int v = room.pick("Yard lamp");
    const int few = dice.choice({1, 1, 2}), more = dice.choice({2, 3, 4});                             // both are thrown
    for (int k = v == 0 ? few : v == 1 ? more : 1; k > 0; k--) {
      const auto [a, b, c, d] = dice.choice(ways);                         // beside where one walks
      const double x = dice.uniform(a, c), y = dice.uniform(b, d);
      standOn("Yard lamp", {.v = v, .near = v != 2 ? 0.0 : 0.8, .by = Spot{x, y}});
    }
  }
  if (dice.random() < 0.35) standOn("Washing line", {.near = 0.0, .by = doorOut->at});
}

}  // namespace maker
