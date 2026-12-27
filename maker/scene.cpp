#include "scene.h"

#include <algorithm>
#include <cstring>

#include "light_c.h"
#include "looks.h"
#include "times.h"

namespace maker {
namespace {

/** Grams, one for each shape: light things that get knocked over and blown about in Play. As WEIGHTS in litter.py. */
const std::vector<int>* weightsOf(const std::string& name) {
  static const std::vector<std::pair<std::string, std::vector<int>>> all = {{"Drink can", {13, 13, 10, 13, 13}}, {"Cup", {14, 8, 14, 8}}, {"Packet", {4, 4, 2, 18}}, {"Loose paper", {5, 5, 5, 1}}};
  for (const auto& [one, many] : all) if (one == name) return &many;
  return nullptr;
}
/** Bulbs and cables on their own cord swing when they are bumped: about how heavy, in grams, or 0. */
int swings(const std::string& name, int variant) {
  constexpr std::array<int, 6> BULB = {90, 160, 110, 250, 130, 700};
  if (name == "Bare bulb" && variant < 6) return BULB[static_cast<std::size_t>(variant)];
  return name != "Hanging cable" ? 0 : variant == 1 ? 500 : variant == 2 ? 260 : variant == 4 ? 90 : 0;
}

Triple moved(const Place& m, const Triple& p) { return {m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3], m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7], m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11]}; }
Triple longs(const Place& m) { Triple out{}; for (std::size_t k = 0; k < 3; k++) out[k] = std::sqrt(m[k] * m[k] + m[4 + k] * m[4 + k] + m[8 + k] * m[8 + k]); return out; }

Block boxAt(const Triple& low, const Triple& high, const Place& at) {
  Block box = {1e300, 1e300, 1e300, -1e300, -1e300, -1e300};
  for (int n = 0; n < 8; n++) {
    const Triple p = moved(at, {n & 1 ? high[0] : low[0], n & 2 ? high[1] : low[1], n & 4 ? high[2] : low[2]});
    for (std::size_t k = 0; k < 3; k++) { box[k] = std::min(box[k], p[k]); box[3 + k] = std::max(box[3 + k], p[k]); }
  }
  return box;
}

template <class T> void put(std::string& to, const T& what) { char bytes[sizeof(T)]; std::memcpy(bytes, &what, sizeof(T)); to.append(bytes, sizeof(T)); }

/** What it is like to something that rolls: a can or cup round, crumpled paper a ball, all else flat or a box. Moves middle to the middle of its axis. */
Value::Dict shapeOf(const Whole& one, Triple& middle) {
  const Triple &low = one.low, &high = one.high;
  const double x = high[0] - low[0], z = high[2] - low[2];
  if (one.name == "Drink can" && one.variant < 4) {
    const bool lies = one.variant == 3;
    const double r = lies ? z / 2 : x / 2;
    return {{"kind", "round"}, {"axis", lies ? Value::List{1, 0, 0} : Value::List{0, 0, 1}}, {"r0", r}, {"r1", r}, {"h", lies ? x : z}};
  }
  if (one.name == "Cup") {
    const auto [r0, r1, h] = one.variant == 0 || one.variant == 2 ? Triple{0.029, 0.0433, 0.1172} : Triple{0.0285, 0.0487, 0.118};
    const double tilt = one.variant > 1 ? std::atan2(r1 - r0, h) : PI / 2;
    if (one.variant > 1) middle = {(low[0] + r0 * std::sin(tilt) + high[0] - r1 * std::sin(tilt)) / 2, 0, (r0 + r1) / 2 * std::cos(tilt)};       // on its side the wide end is higher
    return {{"kind", "round"}, {"axis", Value::List{std::cos(tilt), 0, std::sin(tilt)}}, {"r0", r0}, {"r1", r1}, {"h", h}};
  }
  if (one.name == "Loose paper" && one.variant == 2) return {{"kind", "ball"}, {"r0", z / 2}};
  return {{"kind", z < 0.02 || one.name == "Loose paper" || (one.name == "Packet" && one.variant < 2) ? "flat" : "box"}};
}

/** A light thing that can be knocked about. It is left out of the light, as no shadow should stay behind when it moves. */
void addLoose(Things& to, const Whole& one, const Place& at, const std::vector<std::int32_t>& kinds, int grams) {
  const Triple half = (one.high - one.low) * 0.5;
  Triple middle = {(one.low[0] + one.high[0]) / 2, (one.low[1] + one.high[1]) / 2, (one.low[2] + one.high[2]) / 2};
  Value::Dict shape = shapeOf(one, middle);
  shape.emplace_back("half", half);
  const auto& data = one.data;
  std::vector<Row9> points(data.point.begin(), data.point.end());
  for (auto& p : points) for (std::size_t k = 0; k < 3; k++) p[k] = static_cast<float>(static_cast<double>(p[k]) - middle[k]);
  for (std::size_t n = 0; n < kinds.size(); n++) { // texture places as the viewer uses them, as in cutUp
    const Material& kind = to.materials.all[static_cast<std::size_t>(kinds[n])];
    if (!kind.scan) continue;
    const auto size = static_cast<float>(kind.number("size", 1.0));
    std::vector<char> mine(points.size());
    for (std::size_t t = 0; t < data.tri.size(); t++) if (data.slot[t] == n) for (const auto p : data.tri[t]) mine[static_cast<std::size_t>(p)] = 1;
    for (std::size_t p = 0; p < points.size(); p++) if (mine[p]) { points[p][6] /= size; points[p][7] /= size; }
  }
  for (const auto& [from, end] : {std::pair<std::size_t, std::size_t>{0, 3}, {3, 6}, {6, 8}, {8, 9}}) for (const auto& p : points) for (std::size_t k = from; k < end; k++) put(to.looseBytes, p[k]);
  Value::List groups;
  std::int64_t done = 0;
  for (std::size_t n = 0; n < kinds.size(); n++) {
    std::int64_t many = 0;
    for (std::size_t t = 0; t < data.tri.size(); t++) if (data.slot[t] == n) { put(to.looseBytes, data.tri[t]); many++; }
    if (many) groups.push_back(Value::List{done * 3, many * 3, static_cast<int>(kinds[n])});
    done += many;
  }
  for (const auto kind : kinds) set(to.materials.all[static_cast<std::size_t>(kind)].words, "loose", 1);       // so its pictures are fetched
  const Triple long_ = longs(at);
  Value::List turned;
  for (std::size_t i = 0; i < 3; i++) for (std::size_t k = 0; k < 3; k++) turned.push_back(at[4 * i + k] / long_[k]);
  to.loose.push_back(Value::Dict{{"name", one.name}, {"points", static_cast<std::int64_t>(points.size())}, {"triangles", static_cast<std::int64_t>(data.tri.size())}, {"groups", groups},
    {"at", moved(at, middle)}, {"rot", turned}, {"grams", grams}, {"shape", shape}});
}

/** What swings, and round where. */
Value hanging(const Whole& one, const Place& at, int grams) {
  Triple low = {1e300, 1e300, 1e300}, high = {-1e300, -1e300, -1e300};
  for (const auto& p : one.data.point) { const Triple q = moved(at, wide(p.data())); for (std::size_t k = 0; k < 3; k++) { low[k] = std::min(low[k], q[k]); high[k] = std::max(high[k], q[k]); } }
  return Value::Dict{{"low", low}, {"high", high}, {"pivot", Triple{at[3], at[7], at[11]}}, {"grams", grams}};
}

/** Moves things a fraction of a millimetre where their faces share a plane: see light.c. */
void nudgeAll(std::vector<Thing>& all) {
  std::vector<int> first = {0};
  std::vector<double> face, box, by(3 * all.size());
  for (const auto& one : all) {
    const Place back = turnBack(one.at);
    const Triple long_ = longs(one.at);
    const double size = std::max({long_[0], long_[1], long_[2]});
    for (const Row7& f : one.data.face) {
      const Triple w = wide(f.data());
      const Triple way = {w[0] * back[0] + w[1] * back[4] + w[2] * back[8], w[0] * back[1] + w[1] * back[5] + w[2] * back[9], w[0] * back[2] + w[1] * back[6] + w[2] * back[10]};
      const double far = norm(way);
      for (const double x : way) face.push_back(x / far);
      for (const double x : moved(one.at, wide(f.data() + 3))) face.push_back(x);
      face.push_back(static_cast<double>(f[6]) * size);
    }
    first.push_back(static_cast<int>(face.size() / 7));
    box.insert(box.end(), one.box.begin(), one.box.end());
  }
  nudge(static_cast<int>(all.size()), first.data(), face.data(), box.data(), by.data());
  for (std::size_t n = 0; n < all.size(); n++) for (std::size_t k = 0; k < 3; k++) all[n].at[4 * k + 3] += by[3 * n + k];
}

}  // namespace

Place turnBack(const Place& at) {
  const Triple a = {at[0], at[1], at[2]}, b = {at[4], at[5], at[6]}, c = {at[8], at[9], at[10]};
  const Triple x = cross(b, c), y = cross(c, a), z = cross(a, b);
  const double all = dot(a, x);
  return {x[0] / all, y[0] / all, z[0] / all, 0, x[1] / all, y[1] / all, z[1] / all, 0, x[2] / all, y[2] / all, z[2] / all, 0};
}

Things thingsOf(Room& room, const Fine& fine) {
  Things out;
  {
    const Sight sight(room);
    out.from = sight.viewpoint();
    out.hover = sight.hover(out.from);
  }
  const double turn = radians(room.dice.uniform(0, 360));
  out.building = buildingOf(room, out.materials);
  Thing building;
  building.data = out.building.made.view();
  building.at = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
  building.kinds = out.building.kinds;
  building.box = {1e300, 1e300, 1e300, -1e300, -1e300, -1e300};
  for (const auto& p : building.data.point) for (std::size_t k = 0; k < 3; k++) { building.box[k] = std::min(building.box[k], static_cast<double>(p[k])); building.box[3 + k] = std::max(building.box[3 + k], static_cast<double>(p[k])); }
  out.all.push_back(std::move(building));

  const auto where = room.itemPlaces();
  for (std::size_t n = 0; n < room.items.size(); n++) {
    const Item& item = room.items[n];
    if (item.cut) continue;
    Place at{};
    std::copy_n(where.begin() + static_cast<std::ptrdiff_t>(12 * n), 12, at.begin());
    const Whole& one = fine.of(item.name, item.variant, item.sizes);
    const auto* weights = weightsOf(item.name);
    const std::string lamp = !weights && isLamp(item.name) ? item.name : "";
    const std::optional<Lamp> lit = lamp.empty() ? std::optional<Lamp>() : Lamp{};
    std::vector<std::int32_t> kinds;
    const auto swing = weights ? 0 : swings(item.name, item.variant);
    if (swing) out.hangs.push_back(hanging(one, at, swing));
    for (const auto& recipe : dressed(item.name, item.variant, one.materials, item.look, lit, room.parts.prints())) kinds.push_back(out.materials.number(recipe, lamp));
    if (weights) { addLoose(out, one, at, kinds, weights->at(static_cast<std::size_t>(item.variant))); continue; }
    out.all.push_back({item.name, one.data, at, std::move(kinds), boxAt(one.low, one.high, at)});
  }

  const Whole& drone = fine.of("Drone", 0);
  Thing flying{"Drone", drone.data, {std::cos(turn), -std::sin(turn), 0, out.hover[0], std::sin(turn), std::cos(turn), 0, out.hover[1], 0, 0, 1, out.hover[2]}, {}, {}};
  for (const auto& words : drone.words) flying.kinds.push_back(out.materials.add(*words.dict()));
  flying.box = boxAt(drone.low, drone.high, flying.at);
  out.all.push_back(std::move(flying));
  nudgeAll(out.all);
  return out;
}

Scene joined(const Things& things) {
  const auto& all = things.all;
  std::vector<std::size_t> point = {0}, tri = {0}, site = {0};
  for (const auto& one : all) { point.push_back(point.back() + one.data.point.size()); tri.push_back(tri.back() + one.data.tri.size()); site.push_back(site.back() + one.data.probe.size()); }
  Scene s;
  s.points.resize(point.back()); s.lightOf.resize(point.back()); s.sortOf.resize(point.back());
  s.triangles.resize(tri.back()); s.kindOf.resize(tri.back()); s.whose.resize(tri.back());
  s.probe.resize(site.back()); s.probeKind.resize(site.back()); s.probeSort.resize(site.back());
  s.droneTri = tri[all.size() - 1]; s.droneSite = site[all.size() - 1]; s.droneEnd = site.back();
  eachLong(all.size(), [&](std::size_t n) {
    const Thing& one = all[n];
    const auto& data = one.data;
    std::array<float, 12> to{}, back{};
    const Place turn = turnBack(one.at);
    for (std::size_t k = 0; k < 12; k++) { to[k] = static_cast<float>(one.at[k]); back[k] = static_cast<float>(turn[k]); }
    const auto place = [&](auto& row) {
      const float x = row[0], y = row[1], z = row[2], a = row[3], b = row[4], c = row[5];
      for (std::size_t k = 0; k < 3; k++) { row[k] = x * to[4 * k] + y * to[4 * k + 1] + z * to[4 * k + 2] + to[4 * k + 3]; row[3 + k] = a * back[k] + b * back[4 + k] + c * back[8 + k]; }
      const float far = std::sqrt(row[3] * row[3] + row[4] * row[4] + row[5] * row[5]) + 1e-12f;
      for (std::size_t k = 3; k < 6; k++) row[k] /= far;
    };
    const Sort sort = one.sort();
    const auto p0 = static_cast<std::int32_t>(point[n]), s0 = static_cast<std::int32_t>(site[n]);
    for (std::size_t k = 0; k < data.point.size(); k++) {
      auto& row = s.points[point[n] + k];
      row = data.point[k];
      place(row);
      s.lightOf[point[n] + k] = data.site[static_cast<std::size_t>(data.spot[k])] + s0;
      s.sortOf[point[n] + k] = sort;
    }
    for (std::size_t k = 0; k < data.tri.size(); k++) {
      const Tri& t = data.tri[k];
      s.triangles[tri[n] + k] = {t[0] + p0, t[1] + p0, t[2] + p0};
      s.kindOf[tri[n] + k] = one.kinds.at(data.slot[k]);
      s.whose[tri[n] + k] = static_cast<std::int32_t>(n);
    }
    for (std::size_t k = 0; k < data.probe.size(); k++) {
      auto& row = s.probe[site[n] + k];
      row = data.probe[k];
      place(row);
      s.probeKind[site[n] + k] = one.kinds.at(data.probeSlot[k]);
      s.probeSort[site[n] + k] = sort;
    }
  });
  return s;
}

void settle(Scene& scene, const Room& room, const Materials& materials) {
  // The outside of a window pane catches all the daylight, but what shows is its inside.
  const std::array<double, 2> half = {room.wide / 2, room.deep / 2};
  const auto high_ = static_cast<float>(room.high);
  auto& probe = scene.probe;
  each(probe.size(), [&](std::size_t n) {
    Row7& p = probe[n];
    bool beyond = p[2] > high_ && p[5] > 0.7f;    // of one in the roof
    for (std::size_t k = 0; k < 2; k++) {         // but not of a car
      const float way = std::fabs(p[3 + k]) > 0.7f ? std::copysign(1.0f, p[3 + k]) : 0.0f;
      beyond |= p[k] * way > static_cast<float>(half[k]) && std::fabs(p[k]) < static_cast<float>(half[k] + 0.35);
    }
    if (beyond && materials.all[static_cast<std::size_t>(scene.probeKind[n])].glass) for (std::size_t k = 3; k < 6; k++) p[k] = -p[k];
  });
  // Inside a garage or shed its walls go on through their corners, up to the outside, and into the ground: there it is as light as just inside.
  const auto clip = [](float& x, double low, double high) { x = static_cast<float>(std::min(std::max(static_cast<double>(x), low), high)); };
  for (const auto& one : room.sheds) {
    const Triple low = {one.box[0], one.box[1], 0.0}, high = {one.box[2], one.box[3], one.top};
    const auto near = [&](const Row7& p, std::size_t many, double by) {
      for (std::size_t k = 0; k < many; k++) if (!(p[k] > low[k] - by && p[k] < high[k] + by)) return false;
      return true;
    };
    each(probe.size(), [&](std::size_t n) {
      Row7& p = probe[n];
      for (std::size_t k = 0; k < 2; k++) for (const bool upper : {false, true}) {
        const double face = upper ? high[k] : low[k];
        if (!(std::fabs(p[k] - face) < 0.03 && p[3 + k] * (upper ? -1.0f : 1.0f) > 0.9f && near(p, 3, 0.3))) continue;
        clip(p[1 - k], low[1 - k] + 0.03, high[1 - k] - 0.03);
        clip(p[2], low[2] + 0.03, 1e300);
      }
    });
    std::vector<char> floors(materials.all.size());                        // and its floor goes on under them
    const auto lies = [](const Row7& p) { return std::fabs(p[2]) < 0.05f && p[5] > 0.9f; };
    for (std::size_t n = 0; n < probe.size(); n++) if (lies(probe[n]) && near(probe[n], 2, -0.3)) floors[static_cast<std::size_t>(scene.probeKind[n])] = 1;
    each(probe.size(), [&](std::size_t n) {
      Row7& p = probe[n];
      if (lies(p) && floors[static_cast<std::size_t>(scene.probeKind[n])] && near(p, 2, 0.12)) for (std::size_t k = 0; k < 2; k++) clip(p[k], low[k] + 0.03, high[k] - 0.03);
    });
  }
}

Outdoors::Outdoors(const Room& of) : areas(of.place.areas.size()), high(static_cast<float>(of.high - 0.002)), top(of.high + 0.07) {
  for (std::size_t n = 0; n < areas; n++) for (const auto& box : roomsOf(of.place.areas[n])) rooms.push_back({box, n});
  for (const auto& one : of.skylights) {          // with the boards round it, 2 cm
    const Box b = turnedBox(one.box, of.quarters);
    shafts.push_back({static_cast<float>(b[0] - 0.025), static_cast<float>(b[1] - 0.025), static_cast<float>(b[2] + 0.025), static_cast<float>(b[3] + 0.025)});
  }
}
bool Outdoors::operator()(const float* spot) const {
  const Flat3 at = {spot[0] + 0.03f * spot[3], spot[1] + 0.03f * spot[4], spot[2] + 0.03f * spot[5]};
  for (const auto& s : shafts) if (at[0] > s[0] && at[0] < s[2] && at[1] > s[1] && at[1] < s[3] && at[2] > high) return true;      // the room's daylight starts at the lower end of a shaft: the shaft itself has the light of the sky
  const auto reaches = [&](const Box& b, double x, double y) { return at[0] > b[0] - x && at[1] > b[1] - y && at[0] < b[2] + x && at[1] < b[3] + y; };
  constexpr double SLACK = GAP + 0.01;            // straight out from a room only: round its corners is the outside of the house
  std::size_t beside = 0, last = areas;
  for (const auto& [box, area] : rooms) {
    if (at[2] < top && at[2] > -0.2 && reaches(box, 0.07, 0.07)) return false;
    if (area != last && (reaches(box, SLACK, 0.07) || reaches(box, 0.07, SLACK))) { beside++; last = area; }     // once for each room, however many boxes it is made of
  }
  return !(beside > 1 && at[2] > -0.2f && at[2] < static_cast<float>(top));                    // in the wall between two rooms
}

Doorways::Doorways(const std::vector<Way>& openings) {
  for (const auto& one : openings) if (!one.down && !(one.at[2] - one.size[1] / 2 > 0.1)) all.push_back(one);
}
bool Doorways::operator()(const float* spot, Sort sort) const {
  if (sort == Sort::Other) return false;
  constexpr double PAST = 0.235;                  // from the inside of an outer wall to just past its outside
  const Triple place = wide(spot);
  for (const auto& [middle, way, size, _] : all) {
    const Triple off = place - middle;
    const double out = -(off[0] * way[0] + off[1] * way[1]), aside = std::fabs(-off[0] * way[1] + off[1] * way[0]);
    if (sort == Sort::Door) { if (std::hypot(out, aside) < size[0] * 1.15) return true; continue; }
    if (out > -0.05 && out < PAST && spot[5] < 0.5f && aside < size[0] / 2 + 0.06 && std::fabs(off[2]) < size[1] / 2 + 0.09 && std::fabs(spot[3] * way[0] + spot[4] * way[1]) < 0.5) return true;
  }
  return false;
}

}  // namespace maker
