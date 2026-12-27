#include "light.h"

#include <algorithm>
#include <numeric>

#include "apart.h"

namespace maker {
namespace {

constexpr int BOUNCES = 4;
constexpr std::size_t LIVE = 24;                  // lamps the viewer draws the light of itself, at most: the strongest
constexpr std::size_t SPOTS = 64;                 // places on a lamp its light is said to come from
constexpr float THROUGH = 0.86f;                  // of the light, what a pane of glass lets through
constexpr Triple SUM = {0.21f, 0.72f, 0.07f};
static_assert(Light::PANES == 5, "one for the sky and one for each way the sun shines, see times.cpp");

/** Windows and open doors: middle, the way in, half their width, half their height. */
void gateTo(std::vector<float>& to, const Triple& middle, const Way& one) {
  const double w = one.size[0], h = one.size[1];
  const Triple way = one.down ? Triple{0, 0, -1} : Triple{one.way[0], one.way[1], 0};
  const Triple right = one.down ? Triple{w / 2, 0, 0} : Triple{-way[1] * w / 2, way[0] * w / 2, 0}, up = one.down ? Triple{0, h / 2, 0} : Triple{0, 0, h / 2};
  for (const auto& three : {middle, way, right, up}) for (const double x : three) to.push_back(static_cast<float>(x));
}

using Mine = std::vector<std::uint32_t>;
/** Which of a lamp's triangles belong together: two spots on one rail are two lamps. A string of many small ones stays one. */
std::vector<Mine> apartIn(const std::vector<Corners>& ends, const Mine& mine) {
  using Point = std::array<long, 3>;
  std::vector<Point> points;
  for (const auto t : mine) for (const auto& p : ends[t]) points.push_back({whole(p[0] * 2000), whole(p[1] * 2000), whole(p[2] * 2000)});
  std::vector<Point> known = points;
  std::sort(known.begin(), known.end());
  known.erase(std::unique(known.begin(), known.end()), known.end());
  Groups same(known.size());
  std::vector<std::uint32_t> corner(points.size());
  for (std::size_t n = 0; n < points.size(); n++) corner[n] = static_cast<std::uint32_t>(std::lower_bound(known.begin(), known.end(), points[n]) - known.begin());
  for (std::size_t n = 0; n < corner.size(); n += 3) { same.join(corner[n], corner[n + 1]); same.join(corner[n + 1], corner[n + 2]); }
  std::vector<std::uint32_t> tops;
  for (std::uint32_t n = 0; n < known.size(); n++) if (same.top(n) == n) tops.push_back(n);
  struct Part { Triple low{1e300, 1e300, 1e300}, high{-1e300, -1e300, -1e300}; Mine of; };
  std::vector<Part> boxes(std::min<std::size_t>(tops.size(), 200));
  for (std::size_t n = 0; n < mine.size(); n++) {
    const auto k = static_cast<std::size_t>(std::lower_bound(tops.begin(), tops.end(), same.top(corner[3 * n])) - tops.begin());
    if (k >= boxes.size()) continue;
    boxes[k].of.push_back(mine[n]);
    for (const auto& p : ends[mine[n]]) for (std::size_t c = 0; c < 3; c++) { boxes[k].low[c] = std::min(boxes[k].low[c], p[c]); boxes[k].high[c] = std::max(boxes[k].high[c], p[c]); }
  }
  for (auto& b : boxes) for (std::size_t c = 0; c < 3; c++) { b.low[c] -= 0.005; b.high[c] += 0.005; }
  for (std::size_t k = 0; k < boxes.size();) {    // parts right next to each other are one
    const Part here = boxes[k];
    std::vector<Part> rest;
    for (std::size_t n = k + 1; n < boxes.size(); n++) {
      const Part& b = boxes[n];
      bool near = true;
      for (std::size_t c = 0; c < 3; c++) near &= b.low[c] < here.high[c] && b.high[c] > here.low[c];
      if (!near) { rest.push_back(b); continue; }
      for (std::size_t c = 0; c < 3; c++) { boxes[k].low[c] = std::min(boxes[k].low[c], b.low[c]); boxes[k].high[c] = std::max(boxes[k].high[c], b.high[c]); }
      append(boxes[k].of, b.of);
    }
    const bool grew = rest.size() + k + 1 < boxes.size();
    boxes.resize(k + 1);
    append(boxes, rest);
    k = grew ? 0 : k + 1;
  }
  if (boxes.size() < 2 || boxes.size() > 4) return {mine};
  std::vector<Mine> out;
  for (auto& b : boxes) { std::sort(b.of.begin(), b.of.end()); out.push_back(std::move(b.of)); }
  return out;
}

double strength(const LampAt& one) { double all = 0; for (const auto& s : one.spots) all += (s[6] + s[7]) + s[8]; return all; }

LampAt lampOf(const std::vector<Corners>& ends, const std::vector<Triple>& way, const std::vector<double>& area, const Mine& mine, const Material& about, Draws& dice) {
  LampAt one;
  one.low = {1e300, 1e300, 1e300}; one.high = {-1e300, -1e300, -1e300};
  std::vector<double> a;
  for (const auto t : mine) {
    a.push_back(area[t]);
    for (const auto& p : ends[t]) for (std::size_t c = 0; c < 3; c++) { one.low[c] = std::min(one.low[c], p[c]); one.high[c] = std::max(one.high[c], p[c]); }
  }
  const double all = pairwise(a);
  const Triple size = one.high - one.low;
  const auto longest = static_cast<std::size_t>(std::max_element(size.begin(), size.end()) - size.begin());
  one.thick = ((size[0] + size[1] + size[2]) - size[longest]) / 4;
  one.axis[longest] = std::max(size[longest] / 2 - one.thick, 0.0);
  std::vector<double> sums;
  double run = 0;
  for (const double x : a) sums.push_back(run += x / all);
  for (double& x : sums) x /= run;
  std::vector<std::uint32_t> picked;
  for (std::size_t n = 0; n < SPOTS; n++) picked.push_back(mine[std::min(static_cast<std::size_t>(std::upper_bound(sums.begin(), sums.end(), dice.random()) - sums.begin()), mine.size() - 1)]);
  std::array<double, SPOTS> u{}, v{};
  for (double& x : u) x = std::sqrt(dice.random());
  for (double& x : v) x = dice.random();
  one.colour = about.three(about.art ? "mean" : "colour", {}) * about.number("glow", 0);
  const Value* kind = about.word("lamp");
  one.kind = kind ? *kind->text() : OTHERS;
  for (const auto t : mine) for (std::size_t c = 0; c < 3; c++) one.at[c] += (ends[t][0][c] + ends[t][1][c] + ends[t][2][c]) / 3 * area[t];
  for (double& x : one.at) x /= all;
  for (std::size_t c = 0; c < 3; c++) for (const bool back : {false, true}) {
    std::vector<double> facing;
    for (const auto t : mine) facing.push_back(std::max(back ? -way[t][c] : way[t][c], 0.0));
    one.seen[2 * c + back] = pairwise(facing);
  }
  for (std::size_t n = 0; n < SPOTS; n++) {
    const auto t = picked[n];
    std::array<double, 9> row{};
    for (std::size_t c = 0; c < 3; c++) {
      row[c] = ends[t][0][c] * (1 - u[n]) + ends[t][1][c] * (u[n] * (1 - v[n])) + ends[t][2][c] * (u[n] * v[n]);
      row[3 + c] = way[t][c] / area[t];
      row[6 + c] = one.colour[c] * all / static_cast<double>(SPOTS);
    }
    one.spots.push_back(row);
  }
  return one;
}

/** Everything that shines, one for each thing. Strongest first. */
std::vector<LampAt> lampsIn(const Scene& s, const Materials& materials) {
  std::vector<Corners> ends;
  std::vector<Triple> way;
  std::vector<double> area;
  std::vector<std::pair<std::uint64_t, std::uint32_t>> whose;              // of which thing and material, and which it is
  const auto kinds = static_cast<std::uint64_t>(materials.all.size());
  for (std::size_t t = 0; t < s.droneTri; t++) {
    const auto kind = static_cast<std::size_t>(s.kindOf[t]);
    if (!materials.all[kind].glows) continue;
    Corners e{};
    for (std::size_t c = 0; c < 3; c++) e[c] = wide(s.points[static_cast<std::size_t>(s.triangles[t][c])].data());
    Triple w = cross(e[1] - e[0], e[2] - e[0]) * 0.5;
    if (dot(w, wide(s.points[static_cast<std::size_t>(s.triangles[t][0])].data() + 3)) < 0) w = {-w[0], -w[1], -w[2]};
    if (norm(w) > 0) whose.emplace_back(static_cast<std::uint64_t>(s.whose[t]) * kinds + kind, static_cast<std::uint32_t>(ends.size()));
    ends.push_back(e); way.push_back(w); area.push_back(norm(w));
  }
  std::sort(whose.begin(), whose.end());
  Draws dice(1);
  std::vector<LampAt> found;
  for (std::size_t n = 0, next; n < whose.size(); n = next) {
    Mine mine;
    for (next = n; next < whose.size() && whose[next].first == whose[n].first; next++) mine.push_back(whose[next].second);
    for (const auto& part : apartIn(ends, mine)) found.push_back(lampOf(ends, way, area, part, materials.all[whose[n].first % kinds], dice));
  }
  if (found.empty()) return found;
  std::stable_sort(found.begin(), found.end(), [](const LampAt& a, const LampAt& b) { return strength(a) > strength(b); });
  const double most = strength(found[0]);
  std::erase_if(found, [&](const LampAt& one) { return !(strength(one) > 1e-4 * most); });
  std::size_t many = 0;
  for (auto& one : found) if (one.kind != OTHERS) one.live = many++ < LIVE;
  return found;
}

/** What of a lamp is set into something shines nowhere, and is not where its light comes from. free: how much of each spot is not. */
void freed(LampAt& lamp, const float* free) {
  const auto& spots = lamp.spots;
  std::vector<double> share(free, free + SPOTS), flat(SPOTS), any(SPOTS), seen(SPOTS);
  const double all = pairwise(share), much = all / static_cast<double>(SPOTS);
  if (!(much > 0 && much < 0.97)) return;
  lamp.at = {};
  for (std::size_t n = 0; n < SPOTS; n++) for (std::size_t c = 0; c < 3; c++) lamp.at[c] += share[n] * spots[n][c];
  for (double& x : lamp.at) x /= all;
  for (std::size_t n = 0; n < SPOTS; n++) { flat[n] = std::fabs(spots[n][3]); any[n] = std::fabs(spots[n][3]) + std::fabs(spots[n][4]) + std::fabs(spots[n][5]); }
  const double side = pairwise(flat) / static_cast<double>(SPOTS);
  const double whole_ = side > 0.05 ? (lamp.seen[0] + lamp.seen[1]) / std::max(side, 1e-6) : std::accumulate(lamp.seen.begin(), lamp.seen.end(), 0.0) / (pairwise(any) / static_cast<double>(SPOTS));
  for (std::size_t c = 0; c < 3; c++) for (const bool back : {false, true}) {
    for (std::size_t n = 0; n < SPOTS; n++) seen[n] = share[n] * std::max(back ? -spots[n][3 + c] : spots[n][3 + c], 0.0);
    lamp.seen[2 * c + back] = pairwise(seen) / static_cast<double>(SPOTS) * whole_;
  }
}

}  // namespace

Light::Light(const Scene& of, const Room& room, const Materials& materials, const std::vector<Triple>& backs, const Charts& charts_, const Box& near) : scene(of), charts(charts_) {
  const std::size_t sites = scene.probe.size();
  lamps = lampsIn(scene, materials);
  for (const auto& one : room.windows) gateTo(gate, one.at, one);
  // The other buildings one can go into, and their open doors. A door is a little inside.
  std::vector<Block> boxes;
  for (const auto& s : room.sheds) boxes.push_back({s.box[0] - 0.03, s.box[1] - 0.03, -0.1, s.box[2] + 0.03, s.box[3] + 0.03, s.top + 0.02});
  for (const auto& b : boxes) for (const double x : b) shed.push_back(static_cast<float>(x));
  for (const auto& one : room.ways) {
    const Triple way = one.down ? Triple{0, 0, -1} : Triple{one.way[0], one.way[1], 0};
    bool in = false;
    for (const auto& b : boxes) {
      for (const double off : {0.05, 0.1, 0.15}) {
        const Triple p = one.at + way * off;
        in = p[0] > b[0] && p[1] > b[1] && p[2] > b[2] && p[0] < b[3] && p[1] < b[4] && p[2] < b[5];
        if (in) { gateTo(door, p, one); break; }
      }
      if (in) break;
    }
  }
  for (const auto& one : sunWays()) {
    const Triple way = sunWay(one.way, room.facing);
    const double far = norm(way);
    for (const double x : {way[0] / far, way[1] / far, way[2] / far, one.outer}) sun.push_back(static_cast<float>(x));
  }
  for (const auto& one : materials.all) clear.push_back(one.glass ? THROUGH : 0.0f);
  spot.assign(9, 0.0f);
  for (std::size_t n = 0; n < lamps.size(); n++) {
    for (const auto& row : lamps[n].spots) for (const double x : row) spot.push_back(static_cast<float>(x));
    for (const int x : {static_cast<int>(1 + n * SPOTS), static_cast<int>(SPOTS), static_cast<int>(groupOf(lamps[n].kind)), lamps[n].live ? 1 : 0}) lampRows.push_back(x);
  }
  back.resize(3 * sites); out.resize(sites); flat.resize(sites);
  rows = static_cast<int>((sites + WIDE - 1) / WIDE);
  const Outdoors outdoors(room);
  const Doorways doorways(room.ways);
  each(sites, [&](std::size_t n) {
    const auto kind = static_cast<std::size_t>(scene.probeKind[n]);
    const float* p = scene.probe[n].data();
    for (std::size_t c = 0; c < 3; c++) back[3 * n + c] = static_cast<float>(backs[kind][c]);
    out[n] = static_cast<unsigned char>((outdoors(p) && !doorways(p, scene.probeSort[n]) ? 1 : 0) + (materials.all[kind].leaf ? 2 : 0));
  });
  for (std::size_t p = 0; p < scene.points.size(); p++) if (scene.chart[p] >= 0) flat[static_cast<std::size_t>(scene.lightOf[p])] = 1;
  direct.resize(3 * CHANNELS * sites); soft.resize(3 * CHANNELS * sites); pane.resize(3 * PANES * sites);
  std::vector<float> shines(spot.size() / 9);
  across = static_cast<int>(std::ceil((room.plot[2] - room.plot[0]) / SIDE)); along = static_cast<int>(std::ceil((room.plot[3] - room.plot[1]) / SIDE));
  ground.resize(static_cast<std::size_t>(across) * static_cast<std::size_t>(along));
  field = {static_cast<float>(room.plot[0]), static_cast<float>(room.plot[1]), static_cast<float>(SIDE)};
  const GlowRoom all = about();
  glow.reset(glow_new(&all, direct.data(), shines.data()));
  for (std::size_t n = 0; n < lamps.size(); n++) freed(lamps[n], &shines[1 + n * SPOTS]);

  constexpr double WALL = 0.3;                    // metres around it that belong to it too
  const auto in = [&](double x, double y) { return x > near[0] - WALL && y > near[1] - WALL && x < near[2] + WALL && y < near[3] + WALL; };
  close.resize(sites);
  each(sites, [&](std::size_t n) { close[n] = !(out[n] & 1) && in(static_cast<double>(scene.probe[n][0]), static_cast<double>(scene.probe[n][1])); });
  shade.assign(static_cast<std::size_t>(charts.high) * Charts::WIDE, 170);
  for (const auto& row : charts.box) {
    auto& to = in(row[0] + (row[3] + row[6]) / 2, row[1] + (row[4] + row[7]) / 2) ? boxNear : boxFar;
    for (const double x : row) to.push_back(static_cast<float>(x));
  }
}

void Light::light(Step step) {
  const auto shadeOf = [&](const std::vector<float>& box, int hurry) { if (!box.empty()) glow_shade(glow.get(), hurry, box.data(), static_cast<int>(box.size() / 16), Charts::WIDE, shade.data()); };
  const bool all = step == Step::All, hint = step == Step::Hint;
  std::vector<unsigned char> how(close.size());
  for (std::size_t n = 0; n < how.size(); n++) how[n] = all ? GLOW_WELL : !close[n] ? GLOW_FEW_ROUGH : hint ? GLOW_ROUGH : GLOW_WELL;
  if (all || hint) glow_ground(glow.get(), all ? 0 : 2, field.data(), across, along, ground.data());
  glow_looks(glow.get(), how.data(), all || hint);
  std::vector<float> reach(6 * (lamps.size() + 1));
  glow_light(glow.get(), all ? 0 : hint ? 2 : 1, soft.data(), pane.data(), reach.data());
  if (all || hint) shadeOf(boxNear, hint ? 1 : 0);
  if (!hint) shadeOf(boxFar, all ? 0 : 1);
  for (std::size_t n = 0; n < lamps.size(); n++) { lamps[n].from = wide(&reach[6 * n]); lamps[n].to = wide(&reach[6 * n + 3]); }
}

GlowRoom Light::about() const {
  GlowRoom r{};
  r.point = scene.points.data()->data(); r.tri = scene.triangles.data()->data(); r.tri_kind = scene.kindOf.data(); r.site_of = scene.lightOf.data();
  r.clear = clear.data(); r.probe = scene.probe.data()->data(); r.back = back.data(); r.out = out.data(); r.gate = gate.data(); r.sun = sun.data(); r.spot = spot.data();
  r.lamp = lampRows.data(); r.flat = flat.data(); r.shed = shed.data(); r.door = door.data();
  r.tris = static_cast<int>(scene.triangles.size()); r.kinds = static_cast<int>(clear.size()); r.sites = static_cast<int>(scene.probe.size());
  r.gates = static_cast<int>(gate.size() / 12); r.suns = static_cast<int>(sun.size() / 4); r.lamps = static_cast<int>(lamps.size()); r.groups = static_cast<int>(GROUPS);
  r.drone_tri = static_cast<int>(scene.droneTri); r.drone_site = static_cast<int>(scene.droneSite); r.drone_end = static_cast<int>(scene.droneEnd);
  r.bounces = BOUNCES; r.rough = 0; r.sheds = static_cast<int>(shed.size() / 6); r.doors = static_cast<int>(door.size() / 12);
  return r;
}

std::pair<Light::Mix, Light::Mix> Light::mix(const TimeOfDay& time) const {
  Mix day{}, bulbs{};
  for (std::size_t c = 0; c < 3; c++) day[0][c] = time.window / PI * time.windowColour[c];
  if (time.sun) day[1 + sunOf(time)] = time.sun->colour * time.sun->strength;
  day[CHANNELS - 1] = {1, 1, 1};                  // the small lights that are always on
  for (const auto& [kind, how] : lampsOf(time).first) {
    Triple own{};
    double many = 0;
    for (const auto& lamp : lamps) if (lamp.kind == kind) {
      const double most = std::max({lamp.colour[0], lamp.colour[1], lamp.colour[2]});
      own = own + Triple{lamp.colour[0] / most, lamp.colour[1] / most, lamp.colour[2] / most};
      many++;
    }
    Triple& to = bulbs[PANES + groupOf(kind)];
    for (std::size_t c = 0; c < 3; c++) to[c] = how.power * (how.colour && many > 0 ? (*how.colour)[c] / std::max(own[c] / many, 0.05) : 1.0);
  }
  return {day, bulbs};
}

std::vector<std::int32_t> Light::sees(const Flat3& eye, const Flat3& look) const {
  constexpr int ACROSS = 96, DOWN = 60;
  constexpr double HALF = 18.0 / 14;              // a 14 mm lens
  Triple ahead = wide(look.data()) - wide(eye.data());
  ahead = ahead * (1 / norm(ahead));
  Triple right = cross(ahead, {0, 0, 1});
  right = right * (1 / norm(right));
  const Triple up = cross(right, ahead);
  std::vector<Flat3> way;
  for (int y = 0; y < DOWN; y++) for (int x = 0; x < ACROSS; x++) {
    const double a = (x + 0.5) / ACROSS * 2 - 1, b = (y + 0.5) / DOWN * 2 - 1;
    const Triple w = ahead + right * (a * HALF) + up * (b * HALF * DOWN / ACROSS);
    const double far = norm(w);
    way.push_back({static_cast<float>(w[0] / far), static_cast<float>(w[1] / far), static_cast<float>(w[2] / far)});
  }
  std::vector<std::int32_t> site(way.size());
  glow_meets(glow.get(), eye.data(), way.data()->data(), static_cast<int>(way.size()), site.data());
  return site;
}

double Light::exposure(const TimeOfDay& time, const std::vector<std::int32_t>& seen) const {
  const auto [day, bulbs] = mix(time);
  const bool on = lampsOf(time).second;
  const Triple sky = time.openSky();
  std::vector<double> bright;
  for (const auto site : seen) {
    const auto at = static_cast<std::size_t>(std::max(site, 0));
    Triple got{};
    for (std::size_t c = 0; c < 3; c++) {
      const float *s = &soft[3 * CHANNELS * at + CHANNELS * c], *d = &direct[3 * CHANNELS * at + CHANNELS * c], *p = &pane[3 * PANES * at + PANES * c];
      double through = 0, lit = 0;
      for (std::size_t n = 0; n < CHANNELS; n++) got[c] += static_cast<double>(s[n]) * day[n][c];
      for (std::size_t n = 0; n < PANES; n++) through += static_cast<double>(p[n]) * day[n][c];
      got[c] += 0.8 * through;                    // some of it is in the shade
      if (out[at] & 1) got[c] *= sky[c] * time.outer / day[0][c];
      if (on) for (std::size_t n = 0; n < CHANNELS; n++) lit += static_cast<double>(s[n] + d[n]) * bulbs[n][c];
      got[c] += lit;
      if (time.sun) got[c] += static_cast<double>(d[1 + sunOf(time)]) * time.sun->strength * time.sun->colour[c];
      got[c] *= static_cast<double>(back[3 * at + c]);
      if (site < 0) got[c] = 0.4 * time.view * time.viewColour[c];
    }
    bright.push_back(std::log(dot(got, SUM) + 1e-5));
  }
  const double middle = std::exp(pairwise(bright) / static_cast<double>(bright.size()));
  return std::max(time.exposure - 1.5, std::min(time.exposure + 2.5, std::log2(time.looks / middle)));
}

std::vector<unsigned char> Light::packed() const {
  const std::size_t layer = static_cast<std::size_t>(rows) * WIDE * 4;
  std::vector<unsigned char> made(static_cast<std::size_t>(LAYERS) * layer);
  const GlowRoom all = about();
  pack(&all, direct.data(), soft.data(), pane.data(), made.data(), static_cast<long>(layer));
  return made;
}

}  // namespace maker
