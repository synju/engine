// Everything about a room as one text in JSON, under the names plan.py in the asset library uses.
#include "room.h"

namespace maker {
namespace {

using List = Value::List;
using Dict = Value::Dict;

template <class Many, class Of> Value each(const Many& many, Of of) {
  List out;
  for (const auto& one : many) out.push_back(of(one));
  return out;
}
Value boxOr(const std::optional<Box>& box) { return box ? Value(*box) : Value(); }
Value maybe(const std::string& asked) { return asked.empty() ? Value() : Value(asked); }

Value about(const Area& a) {
  return Dict{{"job", a.job}, {"box", a.box}, {"void", boxOr(a.gap)}, {"corner", a.gap ? Value(a.corner) : Value()}, {"surface", a.surface}, {"walls", static_cast<std::int64_t>(a.walls)}};
}
Value about(const Doorway& d) {
  Value leaf;
  if (d.leaf) leaf = Dict{{"wall", d.leaf->wall}, {"hinge", d.leaf->hinge}, {"way", d.leaf->way}, {"angle", d.leaf->angle}, {"variant", d.leaf->variant}};
  return Dict{{"at", d.at}, {"along", d.along}, {"wide", d.wide}, {"high", d.high}, {"leaf", leaf}};
}
Value about(const Wall& w) {
  return Dict{{"side", w.side}, {"line", w.line}, {"ends", w.ends}, {"at", w.at}, {"length", w.length}, {"area", w.area}, {"outer", w.outer},
    {"holes", each(w.holes, [](const Hole& h) { return List{h.x, h.low, h.wide, h.tall, nameOf(h.what), h.which}; })}, {"surface", w.surface}, {"number", w.number}};
}
Value about(const Way& w) { return List{w.at, w.down ? Value(Triple{0, 0, -1}) : Value(w.way), w.size}; }
Value about(const std::pair<Triple, Block>& one) { return List{one.first, one.second}; }
Value about(const Item& i) { return List{i.name, i.variant, i.look, i.sizes, i.wall < 0 ? Value() : Value(i.wall), i.wall < 0 ? Value() : Value(i.along), i.cut, i.taken}; }

}  // namespace

std::string Room::json() const {
  const auto all = [](const auto& many) { return each(many, [](const auto& one) { return about(one); }); };
  const auto plain = [](const auto& many) { return each(many, [](const auto& one) { return Value(one); }); };
  Dict out;
  const auto say = [&](const char* name, Value what) { out.emplace_back(name, std::move(what)); };
  say("kind", wish.kind); say("seed", wish.seed);
  say("asked", Dict{{"condition", maybe(wish.condition)}, {"size", maybe(wish.size)}, {"clutter", maybe(wish.clutter)}, {"layout", maybe(wish.layout)}, {"garden", maybe(wish.garden)}, {"upkeep", maybe(wish.upkeep)}});
  say("dice", Dict{{"words", each(dice.words(), [](std::uint32_t w) { return Value(static_cast<std::int64_t>(w)); })}, {"at", dice.at()}, {"kept", dice.kept() ? Value(*dice.kept()) : Value()}});
  say("condition", condition); say("facing", facing);
  say("around", Dict{{"variant", view.variant}, {"name", view.name}, {"heading", view.heading}, {"middle", view.middle}, {"far", view.far}});

  say("place", Dict{{"kind", place.kind}, {"areas", all(place.areas)}, {"doorways", all(place.doorways)}, {"voids", plain(place.voids)}, {"stubs", plain(place.stubs)}, {"pillars", plain(place.pillars)},
    {"wide", place.wide}, {"deep", place.deep}});
  say("walls", all(walls));
  say("wide", wide); say("deep", deep); say("high", high); say("under", under); say("joists", joists); say("top", top); say("here", here);
  say("over", List{List{nameOf(roofed.kind), roofed.slope, roofed.low, roofed.high}, quarters, cover});
  say("skylights", each(skylights, [](const Skylight& s) { return List{s.box, s.variant, s.much}; }));
  say("windows", all(windows)); say("doors", all(doors)); say("ways", all(ways)); say("window_walls", plain(windowWalls));
  say("hidden", all(hidden)); say("between", all(between));
  say("screens", each(screens, [](const Screen& s) { return List{s.flat, s.line, s.a, s.b, s.from, s.to, s.high}; }));
  say("goals", plain(goals));
  say("much", each(much, [](const Much& m) { return List{m.wall, m.x, m.much}; }));
  say("solids", plain(solids)); say("blocks", plain(blocks));
  say("sheds", each(sheds, [](const Shelter& s) { return Dict{{"box", s.box}, {"high", s.high}, {"top", s.top}, {"open", s.open}}; }));
  say("lawn", Dict{{"tall", lawnTall}, {"boxes", plain(lawn)}});
  say("inner", plain(inner)); say("middle", middle); say("entry", entry); say("doorstep", doorstep); say("door", List{door.wall, door.x, door.wide});
  say("plot", plot); say("reach", reach);

  say("items", all(items));
  Dict counts;
  for (const auto& [name, many] : used) counts.emplace_back(name, plain(many));
  say("used", counts);
  // What else was asked of fast.c, and before which item.
  say("clears", each(clears, [](const Clear& c) { return List{static_cast<std::int64_t>(c.before), c.wall, c.x, c.z, c.wide, c.tall, c.out}; }));
  say("walked", walked ? Value(List{static_cast<std::int64_t>(walked->before), plain(walked->to)}) : Value());
  return Value(out).json();
}

std::vector<double> Room::itemPlaces() const {
  const auto many = static_cast<std::size_t>(pieces(fast));
  std::vector<Place> where(many);
  std::vector<int> shape(many);
  places(fast, where.data()->data(), shape.data());
  std::vector<double> out;
  for (const auto& item : items) {
    const Place& at = item.cut ? item.at : where.at(static_cast<std::size_t>(item.piece));
    out.insert(out.end(), at.begin(), at.end());
  }
  return out;
}

}  // namespace maker
