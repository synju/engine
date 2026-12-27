// The ground of a plot: the driveway, the path to the door, sometimes a part of another kind, and the rest.
#include "plots.h"

namespace maker {
namespace {

using Names = std::vector<std::string>;

/** Which shapes of "Ground" are of that kind. */
std::vector<int> shapesOf(const std::string& kind) {
  if (kind == "concrete") return {0, 1, 2};
  const Names others = {"gravel", "dirt", "slabs", "paving", "asphalt", "lawn", "soil"};
  const auto at = std::find(others.begin(), others.end(), kind);
  if (at == others.end()) throw std::runtime_error("no such ground: " + kind);
  return {3 + static_cast<int>(at - others.begin())};
}
Names but(const Names& all, const std::string& one) {
  Names out;
  for (const auto& name : all) if (name != one) out.push_back(name);
  return out;
}
constexpr Place FLAT = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, LEVEL};

}  // namespace

/** What lies there already stays. */
void Plot::lay(const std::string& what, const std::vector<Box>& boxes) {
  const int v = dice.choice(shapesOf(what));      // thrown even if there is some already
  const auto look = room.newLook();
  auto old = std::find_if(looks.begin(), looks.end(), [&](const auto& one) { return one.first == what; });
  if (old == looks.end()) old = looks.insert(looks.end(), {what, {v, look}});
  for (const auto& one : boxes) {
    const Box b = outward(one);
    if (b[2] - b[0] <= 0.02 || b[3] - b[1] <= 0.02 || around(b, laid).empty()) continue;               // not where all of it is covered
    room.cutToSize("Ground", old->second.first, old->second.second, FLAT, {{"area", b}, {"gaps", Value(laid)}});
    laid.push_back(b);
  }
}

void Plot::grounds(std::vector<Face>& faces) {
  const auto [x0, y0, x1, y1] = box;
  const std::string base = garden.all ? "lawn" : dice.choices({"concrete", "gravel", "dirt", "asphalt", "slabs"}, {3, 3, 3, 1.5, 0.7});
  for (const auto& b : outline(rooms, 0.12).parts) laid.push_back(outward(b));
  std::vector<Box> kerbs;
  if (garage) {                                   // its floor
    const int v = dice.choice(shapesOf("concrete"));
    const auto look = room.newLook();
    const Box b = outward(garage->box), &g = garage->box;
    room.cutToSize("Ground", v, look, FLAT, {{"area", b}});
    laid.push_back(b);
    taken.push_back({g[0] - 0.35, g[1] - 0.35, g[2] + 0.35, g[3] + 0.35});
  }
  if (drive) {
    const double half = dice.uniform(1.4, 1.65);
    double end;
    if (garage) end = garage->box[1];
    else if (big && big->side == 2) end = big->at[1];
    else if (house[0] - half < gate && gate < house[2] + half) end = std::min(y0 + dice.uniform(5.5, 7.5), house[1] - 1.0);
    else end = y0 + dice.uniform(5.5, 9);
    lane = Box{gate - half, y0 - 0.3, gate + half, end};
    taken.push_back(*lane);
    drives.push_back(*lane);
    const auto kind = dice.choice(but({"concrete", "gravel", "asphalt", "paving", "slabs"}, base));
    if ((base == "gravel" || base == "dirt" || base == "lawn") && dice.random() < 0.35) {              // only two tracks
      const std::string tracks = dice.choice({"concrete", "slabs"});
      std::vector<Box> two;
      for (const int s : {-1, 1}) two.push_back({gate + s * 0.75 - 0.3, y0 - 0.3, gate + s * 0.75 + 0.3, end});
      lay(tracks, two);
    } else {
      lay(kind, {*lane});
      if (garage && garage->cars == 2) {          // wider in front of the doors
        const Box& g = garage->box;
        const Box apron = {g[0] + 0.15, std::max(g[1] - dice.uniform(4.5, 6), y0 + 0.5), g[2] - 0.15, g[1]};
        lay(kind, {apron});
        taken.push_back(apron);
        drives.push_back(apron);
      }
      if (dice.random() < 0.5) for (const int s : {-1, 1}) kerbs.push_back({gate + s * (half + 0.05), y0 + 0.4, gate + s * (half + 0.05), end - 0.6});
    }
  }
  const auto way = path();
  const std::string kind = dice.random() < 0.8 ? dice.choice(but({"slabs", "paving", "concrete", "gravel"}, base)) : base;
  lay(kind, way);
  append(taken, way);
  ways = way;
  ways.push_back({gate - wide / 2 - 0.2, y0, gate + wide / 2 + 0.2, y0 + 2.2});
  findShed();
  if (shed) if (const auto more = wayToShed(); !more.empty()) {
    lay(kind, more);
    append(taken, more);
    append(ways, more);
  }
  gardenGround(faces, kind);
  if (dice.random() < 0.55 - 0.5 * garden.share) {                         // a strip along one edge
    const int side = dice.choice({0, 1, 3});
    const double deep = dice.uniform(1.0, 2.6);
    const Box strip = side == 0 ? Box{x0, y1 - deep, x1, y1} : side == 1 ? Box{x1 - deep, y0, x1, y1} : Box{x0, y0, x0 + deep, y1};
    lay(dice.choice(but({"dirt", "gravel", "concrete"}, base)), {strip});
  }
  lay(base, {box});
  lay(dice.choice(but({"asphalt", "dirt", "concrete"}, base)), {{x0 - BEYOND, y0 - BEYOND, x1 + BEYOND, y1 + BEYOND}});
  if (!kerbs.empty()) {
    for (auto& k : kerbs) k = outward(k);
    const int v = room.pick("Kerb");
    room.cutToSize("Kerb", v, room.newLook(), {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}, {{"lines", Value(kerbs)}});
  }
}

/** From the door to the gate or the driveway, round the building: rectangles. */
std::vector<Box> Plot::path() {
  const auto [a, b, c, d] = house;
  const double half = dice.uniform(0.45, 0.6), x = doorOut->at[0], y = doorOut->at[1];
  const int side = doorOut->side;
  const double ahead = b - std::min(1.35, (b - box[1]) / 2);               // along the front
  std::vector<Spot> spots = {{x, y}};
  if (side == 1 || side == 3) {
    const double out = side == 1 ? c + 1.35 : a - 1.35;
    spots.push_back({out, y});
    spots.push_back({out, ahead});
  } else if (side == 0) {
    bool left = (x - a < c - x && a - box[0] > 2.1) || c + 2.1 > box[2];
    if (garage && !garage->annex) left = !(garage->box[0] < a);            // not on the side of a garage on its own
    const double out = left ? a - 1.3 : c + 1.3;
    spots.push_back({x, d + 1.3});
    spots.push_back({out, d + 1.3});
    spots.push_back({out, ahead});
  } else spots.push_back({x, ahead});
  spots.push_back({gate, ahead});
  if (!drive) spots.push_back({gate, box[1] - 0.2});
  else if ((*lane)[3] < ahead - half) spots.push_back({gate, (*lane)[3]}); // the driveway ends before it gets there
  std::vector<Box> boxes;
  for (std::size_t n = 0; n + 1 < spots.size(); n++) {
    const auto [p, q] = spots[n];
    const auto [r, s] = spots[n + 1];
    if (std::fabs(p - r) + std::fabs(q - s) <= 0.05) continue;
    const double start = spots[n] == spots[0] ? 0 : half;
    if (p == r) boxes.push_back(s > q ? Box{p - half, q - start, p + half, s} : Box{p - half, s, p + half, q + start});
    else boxes.push_back({std::min(p, r) - half, q - half, std::max(p, r) + half, q + half});
  }
  return boxes;
}

}  // namespace maker
