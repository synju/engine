// The steps of making a room, one after the other, each by itself: thinking it up, putting things in, light, cutting up, and telling about it.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <memory>

#include "finished.h"
#include "lawn.h"
#include "light.h"
#include "light_c.h"

namespace maker {
namespace {

constexpr int VERSION = 42;                       // as in live.py: what the files look like
constexpr double COVER = 0.05;                    // metres: the steps of how low rain falls, in ground.bin
constexpr double GROUND = -0.05, TALL = 1.65;     // the ground of the photo far away, and how high above it the camera stood

using List = Value::List;
using Dict = Value::Dict;

Value number(std::size_t n) { return static_cast<std::int64_t>(n); }
Value seedOf(const std::string& text) {           // a number, if it is one
  const bool digits = !text.empty() && text.size() < 19 && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
  return digits ? Value(static_cast<std::int64_t>(std::strtoll(text.c_str(), nullptr, 10))) : Value(text);
}
Triple wideOf(const Flat3& a) { return wide(a.data()); }

/** Which triangles may be on a flat surface with light of its own: those indoors, not of glass or leaves, and none that shine. */
std::vector<char> fitting(const Scene& s, const Room& room, const Materials& materials) {
  const Outdoors outdoors(room);
  const Doorways doorways(room.ways);
  std::vector<char> outer(s.points.size()), fit(s.triangles.size());
  each(outer.size(), [&](std::size_t n) { outer[n] = outdoors(s.points[n].data()) || doorways(s.points[n].data(), s.sortOf[n]); });
  each(s.droneTri, [&](std::size_t t) {
    const Material& kind = materials.all[static_cast<std::size_t>(s.kindOf[t])];
    const Tri& p = s.triangles[t];
    fit[t] = !kind.glass && !kind.leaf && !kind.glows && !outer[static_cast<std::size_t>(p[0])] && !outer[static_cast<std::size_t>(p[1])] && !outer[static_cast<std::size_t>(p[2])];
  });
  return fit;
}

/** For each square of the ground: how open it is, and how low rain falls there. */
std::vector<unsigned char> groundOf(const Scene& s, const Room& room, const Materials& materials, const Light& light) {
  std::vector<Tri> hard;                          // rain falls through leaves
  for (std::size_t t = 0; t < s.triangles.size(); t++) if (!materials.all[static_cast<std::size_t>(s.kindOf[t])].leaf) hard.push_back(s.triangles[t]);
  std::vector<float> tops(light.ground.size());
  const std::array<float, 3> field = {static_cast<float>(room.plot[0]), static_cast<float>(room.plot[1]), static_cast<float>(Light::SIDE)};
  cover(s.points.data()->data(), 9, hard.data()->data(), static_cast<long>(hard.size()), field.data(), light.across, light.along, tops.data());
  std::vector<unsigned char> out;
  for (std::size_t n = 0; n < tops.size(); n++) { out.push_back(light.ground[n]); out.push_back(static_cast<unsigned char>(std::clamp(std::ceil(tops[n] / static_cast<float>(COVER)), 0.0f, 255.0f))); }
  return out;
}

/** Texture places as the viewer uses them: one copy of the picture is 1. And 2 more on the edge for what is outside, 4 at a doorway. */
void finishPoints(Scene& s, const Room& room, const Materials& materials) {
  std::vector<std::int32_t> used(s.points.size());
  for (std::size_t t = 0; t < s.triangles.size(); t++) for (const auto p : s.triangles[t]) used[static_cast<std::size_t>(p)] = s.kindOf[t];
  std::vector<float> scale;
  std::vector<char> turned;
  for (const auto& one : materials.all) {
    const Value* turn = one.word("turn");
    scale.push_back(one.scan ? static_cast<float>(one.number("size", 1.0)) : 1.0f);
    turned.push_back(one.scan && turn && turn->yes());
  }
  auto openings = room.ways;
  append(openings, room.doors);
  const Outdoors outdoors(room);
  const Doorways doorways(openings);
  each(s.points.size(), [&](std::size_t n) {
    Row9& p = s.points[n];
    const auto kind = static_cast<std::size_t>(used[n]);
    p[6] /= scale[kind]; p[7] /= scale[kind];
    if (turned[kind]) { const float u = p[6]; p[6] = -p[7]; p[7] = u; }
    p[8] += doorways(p.data(), s.sortOf[n]) ? 4.0f : outdoors(p.data()) ? 2.0f : 0.0f;
  });
}

// ---- telling about it

Value timeOf(const TimeOfDay& time, const Room& room, const Light& light, const std::vector<std::int32_t>& seen) {
  const auto [day, bulbs] = light.mix(time);
  const auto [want, on] = lampsOf(time);
  const auto listed = [](const Light::Mix& mix) { return Value(List(mix.begin(), mix.end())); };
  Dict lamps;
  for (const auto& [kind, how] : want) lamps.emplace_back(kind, List{how.colour ? Value(*how.colour) : Value(), how.power});
  Value sun;
  if (time.sun) sun = Dict{{"way", sunWay(time.sun->way, room.facing)}, {"strength", time.sun->strength}, {"colour", time.sun->colour}, {"soft", time.sun->soft}};
  return Dict{{"lit", on}, {"exposure", light.exposure(time, seen)}, {"outer", time.outer}, {"sky", time.openSky()}, {"looks", time.looks}, {"dark", time.dark},
    {"day", listed(day)}, {"bulbs", listed(bulbs)}, {"lamps", lamps}, {"tint", time.viewColour * time.view}, {"sun", sun}};
}

Value lampsOf(const Light& light) {
  List out;
  for (const auto& one : light.lamps) if (one.live)
    out.push_back(Dict{{"kind", one.kind}, {"at", one.at}, {"low", one.low}, {"high", one.high}, {"axis", one.axis}, {"seen", one.seen}, {"colour", one.colour}, {"from", one.from}, {"to", one.to}, {"thick", one.thick}});
  return out;
}

/** What is not building though it lies between its rooms or in the box of one: the notch of an L. */
Value voidsIn(const Room& room) {
  List out;
  const auto add = [&](const Box& b) { out.push_back(List{b[0], b[1], b[2], b[3]}); };
  for (const auto& a : room.place.areas) if (a.gap) add(*a.gap);
  for (const auto& b : room.place.voids) add(b);
  return out;
}

/** Everything one can be in: the rooms, garages and sheds, and all of the plot. eye: a good place to stand. */
Value roomsIn(const Room& room) {
  List out;
  const auto add = [&](const Box& b, double high, const Triple& eye) { out.push_back(Dict{{"low", List{b[0], b[1], 0}}, {"high", List{b[2], b[3], high}}, {"eye", eye}}); };
  for (std::size_t n = 0; n < room.place.areas.size(); n++) {
    const Spot eye = room.openSpot(static_cast<int>(n));
    add(room.place.areas[n].box, room.high, {eye[0], eye[1], std::min(1.75, room.high * 0.6)});
  }
  for (const auto& s : room.sheds) add(s.box, s.top, {(s.box[0] + s.box[2]) / 2, (s.box[1] + s.box[3]) / 2, 1.9});
  add(room.plot, 12, {room.doorstep[0], room.doorstep[1], 1.6});
  return out;
}

Value materialsIn(const Materials& materials, const Pieces& pieces) {
  List out;
  for (std::size_t n = 0; n < materials.all.size(); n++) {
    Dict one = materials.all[n].words;
    set(one, "start", static_cast<std::int64_t>(pieces.starts[n]) * 3);
    set(one, "count", static_cast<std::int64_t>(pieces.starts[n + 1] - pieces.starts[n]) * 3);
    out.push_back(std::move(one));
  }
  return out;
}

template <class T> Value plainly(const std::vector<T>& all) { return Value(all); }

}  // namespace

Finished build(const Parts& parts, const Fine& fine, const Wish& wish, const std::string& name, const Told& told, const Early& early) {
  using Clock = std::chrono::steady_clock;
  const auto began = Clock::now();
  const auto seconds = [&] { return std::chrono::duration<double>(Clock::now() - began).count(); };
  Finished out;

  told({{"doing", "Choosing and placing things"}});
  Room room(parts, wish);
  Things things = thingsOf(room, fine);
  Materials& materials = things.materials;
  Scene scene = joined(things);
  things.buildingPoints = things.all.front().data.point.size();
  things.building.made = {};                      // it is in the scene now
  things.all.front().data = {};
  const double placed = seconds();

  told({{"doing", "Lighting it"}});
  settle(scene, room, materials);
  const Charts charts(scene, things, fitting(scene, room, materials));
  charts.apart(scene);
  std::vector<Triple> back;
  for (auto& one : materials.all) {
    back.push_back(colourOf(one, fine));
    if (one.art && one.glows) set(one.words, "mean", back.back());
  }
  // The part of the building one starts in has its light first.
  Box near{};
  double nearest = 1e300;
  for (const auto& a : room.place.areas) {
    const double x = things.hover[0], y = things.hover[1], off = std::hypot(x - std::clamp(x, a.box[0], a.box[2]), y - std::clamp(y, a.box[1], a.box[3]));
    if (off < nearest) { nearest = off; near = a.box; }
  }
  Dict times;
  Value lamps, light, ground;
  const auto lights = [&](Light& all, const Scene& of, Light::Step step) {
    all.light(step);
    const auto seen = all.sees(things.from.eye, things.from.look);
    times.clear();
    for (const auto& time : timesOfDay()) times.emplace_back(time.name, timeOf(time, room, all, seen));
    out.light = all.packed();
    out.ground = groundOf(of, room, materials, all);
    out.shade = all.shade;
    lamps = lampsOf(all);
    Dict kinds;
    for (const auto& kind : lampKinds()) kinds.emplace_back(kind, number(groupOf(kind)));
    light = Dict{{"wide", Light::WIDE}, {"rows", all.rows}, {"layers", Light::LAYERS}, {"channels", number(Light::CHANNELS)}, {"suns", number(sunWays().size())}, {"shade", List{Charts::WIDE, charts.high}}, {"kinds", kinds}};
    ground = Dict{{"wide", all.across}, {"high", all.along}, {"side", Light::SIDE}};
  };
  Scene kept;                                     // as it is now, for the steps of its light: what comes next changes it
  if (early) kept = scene;
  const Scene& still = early ? kept : scene;
  auto lit_ = std::make_unique<Light>(still, room, materials, back, charts, near);
  lights(*lit_, still, early ? Light::Step::Hint : Light::Step::All);
  if (!early) lit_.reset();
  double lit = seconds() - placed;

  finishPoints(scene, room, materials);
  Lawn lawn = lawnOf(scene, room, materials);
  scene.probe = {}; scene.probeKind = {}; scene.probeSort = {};
  out.pieces = cutUp(scene, things, room, materials);
  out.inShade.resize(scene.points.size());
  each(scene.points.size(), [&](std::size_t n) { if (scene.chart[n] >= 0) out.inShade[n] = charts.place(scene.points[n].data(), scene.chart[n]); });
  out.points = std::move(scene.points); out.lightOf = std::move(scene.lightOf); out.triangles = std::move(scene.triangles);
  scene.chart = {};
  out.loose = std::move(things.looseBytes);

  int look = -1;
  for (std::size_t n = materials.all.size(); n-- > 0;) if (const Value* family = materials.all[n].word("family"); family && family->text() && *family->text() == "lawn") look = static_cast<int>(n);
  Dict grass = {{"tall", 0}};
  if (!lawn.bytes.empty()) grass = {{"tall", room.lawnTall}, {"wide", lawn.wide}, {"high", lawn.high}, {"side", Lawn::WIDE}, {"fine", static_cast<int>(whole(Lawn::WIDE / Lawn::SMALL))}};
  out.lawn = std::move(lawn.bytes);
  grass.emplace_back("look", look);
  const auto& far = room.view;
  const std::size_t points = out.points.size(), corners = out.triangles.size();
  const auto tell = [&] { return Value(Dict{
    {"version", VERSION}, {"rough", out.rough}, {"kind", wish.kind}, {"seed", seedOf(wish.seed)}, {"name", name}, {"condition", room.condition}, {"times", times}, {"light", light},
    {"points", number(points)}, {"triangles", number(out.pieces.whole)}, {"index", number(corners)}, {"pieces", number(out.pieces.zone.size())}, {"rows", number(out.pieces.rows.size())}, {"placed", number(out.pieces.placed.size())},
    {"copies", List{0.004, 0.012, 0.03}}, {"ways", waysOf(room)}, {"size", Triple{room.wide, room.deep, room.high}}, {"layout", room.place.kind}, {"solids", plainly(room.blocks)}, {"reach", room.reach}, {"top", room.top},
    {"plot", room.plot}, {"lawn", grass}, {"ground", ground}, {"areas", number(room.place.areas.size())}, {"rooms", roomsIn(room)}, {"voids", voidsIn(room)}, {"materials", materialsIn(materials, out.pieces)},
    {"loose", things.loose}, {"hangs", things.hangs},
    {"around", Dict{{"picture", std::string("around_") + far.name + ".jpg"}, {"heading", far.heading}, {"far", far.far}, {"middle", Triple{far.middle[0], far.middle[1], GROUND + TALL}}, {"ground", GROUND}}},
    {"eye", wideOf(things.from.eye)}, {"look", wideOf(things.from.look)}, {"drone", wideOf(things.hover)}, {"lamps", lamps}}).json(); };
  out.rough = static_cast<bool>(early);
  out.about = tell();

  namespace fs = std::filesystem;
  const fs::path ready = fine.folder;
  for (const auto& picture : materials.art) out.pictures.emplace_back((ready / ".." / "art" / (picture + ".png")).string(), fileOf(picture));
  for (const auto& one : fs::directory_iterator(ready / "drone")) if (one.path().extension() == ".png") out.pictures.emplace_back(one.path().string(), one.path().filename().string());
  out.sums = {{"done", seedOf(wish.seed)}, {"condition", room.condition}, {"points", number(out.points.size())}, {"triangles", number(out.pieces.whole)}, {"materials", number(materials.all.size())}};
  if (early) {
    early(out, true);
    out.points = {}; out.lightOf = {}; out.inShade = {}; out.triangles = {};
    lights(*lit_, kept, Light::Step::Near);
    out.about = tell();
    early(out, false);
    lights(*lit_, kept, Light::Step::All);
    lit = seconds() - placed;
    out.rough = false;
    out.about = tell();
  }
  out.placed = placed; out.lit = lit;
  return out;
}

}  // namespace maker
