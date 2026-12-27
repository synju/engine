// What stands in a workshop, room by room: every room has a job and is filled for it. Things are where people leave them:
// furniture square against the walls, with a way to walk up to it, loose things along the walls and in the corners. A few break
// these rules, more of them in a messy place.
#include "room.h"

namespace maker {
namespace {

using Names = std::vector<std::string>;
using Many = std::vector<std::size_t>;            // numbers of items
const Names HEAVY = {"Crate", "Toolbox", "Bucket", "Power tools"}, LIGHT = {"Jar", "Bottle", "Mug", "Hand tools"};
const Names BOXES = {"Cardboard box", "Toolbox"}, PAPERS = {"Papers", "Cardboard box"};

/** What stands in one of the rooms. */
struct Made { Many benches, racks, cabinets, cases, shelves; Kept counter, fridge, table, toilet, basin; };

double sizeOf(const Area& a) {
  const auto of = [](const Box& b) { return (b[2] - b[0]) * (b[3] - b[1]); };
  return of(a.box) - (a.gap ? of(*a.gap) : 0);
}
bool hasJob(const Room& room, const char* job) { return std::any_of(room.place.areas.begin(), room.place.areas.end(), [&](const Area& a) { return a.job == job; }); }
int full(double x) { return static_cast<int>(x); }
Many first(const Many& all, std::size_t many) { return {all.begin(), all.begin() + static_cast<std::ptrdiff_t>(std::min(many, all.size()))}; }
std::uint64_t onlyWall(const Item& item) { return std::uint64_t{1} << item.wall; }
Against by(const Item& thing, double spread) { return {.walls = onlyWall(thing), .near = thing.along, .spread = spread}; }

// ---------------------------------------------------------------- overhead

void beams(Room& room, const Area& main) {
  Dice& dice = room.dice;
  if (!room.skylights.empty() || room.joists || room.under < room.high - 0.003 || main.gap || !room.place.stubs.empty() || !room.place.pillars.empty() || dice.random() > 0.7) return;
  const auto [x0, y0, x1, y1] = main.box;
  for (const bool along : {false, true}) {        // they come ready made in some lengths
    const double size = along ? y1 - y0 : x1 - x0, across = along ? x1 - x0 : y1 - y0;
    const auto length_ = std::find_if(widths().begin(), widths().end(), [&](double w) { return std::fabs(w - size) < 1e-6; });
    if (length_ == widths().end()) continue;
    const int v = room.pick("Beam"), many = dice.choice({2, 3, 3, 4});
    const auto look = room.newLook();
    for (int n = 0; n < many; n++) {
      const double off = ((n + 0.5) / many - 0.5) * across, x = (x0 + x1) / 2 + (along ? off : 0), y = (y0 + y1) / 2 + (along ? 0 : off);
      room.putAt(room.make("Beam", v, look, {{"length", *length_}}), along ? Place{0, -1, 0, x, 1, 0, 0, y, 0, 0, 1, room.high} : Place{1, 0, 0, x, 0, 1, 0, y, 0, 0, 1, room.high});
    }
    return;
  }
}

/** Every room has both kinds of lamp: which of them is on depends on the time of day. */
void light(Room& room, double space) {
  const int bulbs = space > 14 ? room.dice.choice({1, 1, 2}) : 1;
  const auto put = [&](const char* name, long many) {
    for (; many > 0; many--) for (int k = 0; k < 6; k++) if (room.fromCeiling(room.make(name))) break;                     // another shape if one is too long
  };
  put("Strip light", std::max(1L, whole(space / 13)));
  put("Bare bulb", bulbs);
}

/** The lengths these are saved in that fit. */
std::vector<double> lengths(std::vector<double> all, double most) {
  for (const double w : widths()) all.push_back(rounded(w - 0.1, 3));
  std::erase_if(all, [&](double x) { return !(x <= most); });
  return all;
}

void overhead(Room& room, const Area& a, int many = 1) {
  Dice& dice = room.dice;
  const double most = a.box[2] - a.box[0] - 0.05;
  const auto pipes = lengths({2.4}, most);
  if (pipes.empty()) return;
  const double longest = *std::max_element(pipes.begin(), pipes.end());
  if (many > 1 && dice.random() < 0.65) if (const auto ducts = lengths({2.2, 3.4}, most); !ducts.empty()) {
    const double size = dice.choice({ducts.front(), ducts[std::min<std::size_t>(1, ducts.size() - 1)], ducts.back()});
    room.fromCeiling(room.make("Duct", {}, {}, {{"length", size}}), 50, true);
  }
  for (int k = many > 1 ? dice.choice({1, 1, 2}) : 1; k > 0; k--) {
    const double size = dice.choice({std::min(2.4, longest), longest, longest});
    room.fromCeiling(room.make("Pipe", {}, {}, {{"length", size}}), 50, true);
  }
}

// ---------------------------------------------------------------- against the walls

Many several(Room& room, const char* name, int many, int tries = 60, double corner = 0) {
  Many out;
  for (int k = 0; k < many; k++) if (const auto one = room.furniture(room.make(name), tries, 0.45, {.corner = corner})) out.push_back(*one);
  return out;
}
/** On the same wall, as close to it as there is space. */
Kept beside(Room& room, std::size_t thing, const Item& item, double spread) { return room.furniture(item, 90, 0.45, by(room.items[thing], spread)); }

void ladder(Room& room, const Many& racks) {
  const int v = room.pick("Ladder");
  Against where{.corner = 0.5};
  if (v == 2 || v == 3 || v == 4)                 // leans on a wall, by the rack if there is one
    where = !racks.empty() && room.dice.random() < 0.6 ? by(room.items[racks[0]], 1.6) : Against{.corner = 0.4};
  room.furniture(room.make("Ladder", v), 60, 0.45, where);
}

Made bigMain(Room& room, double space) {
  Dice& dice = room.dice;
  Made made;
  made.benches = several(room, "Workbench", 2 + (space > 22), 90);
  made.racks = several(room, "Metal rack", hasJob(room, "store") ? 1 : 2, 60, 0.4);
  made.cabinets = several(room, "Filing cabinet", dice.choice({1, 2}), 60, 0.5);
  if (!hasJob(room, "kitchen") && dice.random() < 0.3) {                   // a kitchen corner
    made.counter = room.furniture(room.make("Kitchen counter", 2), 90, 0.45, {.corner = 0.8});
    if (made.counter) { const int v = dice.choice({1, 4, 4}); made.fridge = beside(room, *made.counter, room.make("Fridge", v), 1.5); }
  }
  if (dice.random() < 0.8) ladder(room, made.racks);
  return made;
}

Made bigStore(Room& room, double space) {
  Made made;
  made.racks = several(room, "Metal rack", 2 + (space > 6.5) + (space > 9), 60, 0.6);
  if (room.dice.random() < 0.5) ladder(room, made.racks);
  made.cabinets = several(room, "Filing cabinet", room.dice.choice({0, 1}), 60, 0.6);
  return made;
}

Made bigOffice(Room& room, double space) {
  Made made;
  made.benches = several(room, "Desk", 1 + (space > 8), 90);
  if (made.benches.empty()) {                     // the smallest ones: both if there is space, but only the first is worked at
    const auto desk = room.furniture(room.make("Desk", 4), 90), bench = room.furniture(room.make("Workbench", 6), 90);
    if (desk || bench) made.benches = {desk ? *desk : *bench};
  }
  made.cases = several(room, "Bookcase", 1 + (space > 9), 60, 0.6);
  made.cabinets = several(room, "Filing cabinet", room.dice.choice({1, 1, 2}) + (space > 9), 60, 0.6);
  return made;
}

Made bigKitchen(Room& room, double space) {
  Dice& dice = room.dice;
  Made made;
  auto order = space > 6 ? dice.sample(std::vector<int>{0, 1, 3, 4, 5}, 5) : dice.sample(std::vector<int>{2, 3, 4}, 3);      // leave space for a fridge
  if (space > 6) order.push_back(2);
  for (const int v : order) if ((made.counter = room.furniture(room.make("Kitchen counter", v), 40, 0.45, {.corner = 0.6}))) break;
  auto fridges = dice.sample(std::vector<int>{0, 2, 3}, 3);
  if (!(dice.random() < 0.8)) fridges.clear();
  append(fridges, {1, 4});
  for (const int v : fridges) {
    if (made.counter) made.fridge = beside(room, *made.counter, room.make("Fridge", v), 1.9);
    if (!made.fridge) made.fridge = room.furniture(room.make("Fridge", v), 30, 0.45, {.corner = 0.7});
    if (made.fridge) break;
  }
  if (space > 4.6) for (const int v : dice.sample(std::vector<int>{0, 1, 2, 3, 4}, 5)) if ((made.table = room.furniture(room.make("Table", v), 40, 0.6, {.corner = 0.3}))) break;
  return made;
}

Made bigBathroom(Room& room, double space) {
  Made made;
  made.toilet = room.furniture(room.make("Toilet"), 120, 0.35, {.corner = 0.5});
  if (space > 3.1 && room.dice.random() < 0.6) room.furniture(room.make("Shower"), 80, 0.3, {.corner = 1.0});
  for (const int v : {room.dice.range(5), 0, 1}) if ((made.basin = room.furniture(room.make("Basin", v), 80, 0.35))) break;    // another one if it is too wide
  return made;
}

Made big(Room& room, const Area& a, double space) {
  if (a.job == "main") return bigMain(room, space);
  if (a.job == "store") return bigStore(room, space);
  if (a.job == "office") return bigOffice(room, space);
  if (a.job == "kitchen") return bigKitchen(room, space);
  if (a.job == "bathroom") return bigBathroom(room, space);
  if (a.job != "corridor") throw std::runtime_error("no such job for a room: " + a.job);
  Made made;
  made.cabinets = several(room, "Filing cabinet", room.dice.choice({0, 1, 1}), 60, 0.7);
  return made;
}

// ---------------------------------------------------------------- what hangs on the walls

/** What has its own place there. */
void firstOnTheWall(Room& room, const Area& a, const Made& made) {
  Dice& dice = room.dice;
  const auto at = [&](const char* name, std::optional<int> v, double low, double high, std::size_t thing, int tries, double spread) {
    const Item host = room.items[thing];
    return room.hangUp(room.make(name, v), low, high, host.wall, host.along, tries, spread);
  };
  if (made.counter) {
    const int shape = room.items[*made.counter].variant;
    for (int k = a.job == "kitchen" ? dice.choice({1, 2}) : 1; k > 0; k--) {
      std::optional<int> v;
      if (shape != 2 && shape != 5) v = dice.range(4);
      at("Wall cupboard", v, 1.42, 1.52, *made.counter, 60, 0.7);
    }
    at("Wall socket", {}, 1.12, 1.25, *made.counter, 30, 0.9);
    if (!at("Towel", {}, 1.25, 1.4, *made.counter, 60, 1.5)) room.hangUp(room.make("Towel"), 1.3, 1.5);
  }
  if (a.job == "bathroom") {
    if (made.basin) {
      for (const int n : {dice.range(5), 4, 1}) if (at("Mirror", n, 1.22, 1.3, *made.basin, 6, 0.02)) break;
      if (!at("Towel", {}, 1.25, 1.45, *made.basin, 40, 0.9)) room.hangUp(room.make("Towel"), 1.3, 1.5, {}, NOWHERE, 80);
    }
    if (made.toilet && !at("Toilet roll", {}, 0.66, 0.78, *made.toilet, 60, 0.5)) room.hangUp(room.make("Toilet roll"), 0.66, 0.78);
  }
  if (a.job == "office") for (int k = dice.choice({1, 1, 2}); k > 0; k--) room.hangUp(room.make("Whiteboard"), 1.5, 1.62, {}, NOWHERE, 80);
}

void onTheWalls(Room& room, int number, Made& made) {
  Dice& dice = room.dice;
  const Area& a = room.place.areas[static_cast<std::size_t>(number)];
  const bool main = a.job == "main";
  if (main) for (const auto n : first(made.benches, 2)) room.hangUp(room.make("Tool board"), 1.9, 2.1, room.items[n].wall, room.items[n].along, 30);
  for (const auto& w : room.walls) if (w.area == number) for (const auto& h : w.holes)                 // a switch where you come in
    if (h.what == What::Door || (h.what == What::Opening && a.job != "corridor")) {
      const int way = dice.choice({-1, 1});
      for (const int s : {way, -way}) if (room.hangUp(room.make("Light switch"), 1.2, 1.25, w.number, h.x + s * (h.wide / 2 + 0.2), 12)) break;
      break;
    }
  firstOnTheWall(room, a, made);
  if (main || a.job == "office" || a.job == "kitchen" || (a.job != "bathroom" && dice.random() < 0.25)) room.hangUp(room.make("Clock"), room.high - 0.55, room.high - 0.35);
  const int inMain = dice.choice({1, 2}), inStore = dice.choice({1, 2}), inKitchen = dice.choice({0, 1}), inBathroom = dice.choice({0, 0, 1});      // all are thrown
  for (int k = main ? inMain : a.job == "store" ? inStore : a.job == "office" ? 1 : a.job == "kitchen" ? inKitchen : a.job == "bathroom" ? inBathroom : 0; k > 0; k--)
    if (const auto shelf = room.hangUp(room.make("Wall shelf"), 1.45, 1.75)) made.shelves.push_back(*shelf);
  for (const auto n : first(made.benches, 1)) {   // power by the bench
    auto socket = room.make("Wall socket");
    const double near = room.items[n].along + dice.choice({-1, 1}) * 0.9;
    room.hangUp(std::move(socket), 1.0, 1.25, room.items[n].wall, near, 20);
  }
  for (int k = main ? dice.choice({1, 2}) : dice.choice({0, 1}); k > 0; k--) room.hangUp(room.make("Wall socket"), 0.3, 0.45);
  if (a.job != "corridor") room.hangUp(room.make("Vent"), room.high - 0.45, room.high - 0.3);
  if (main && dice.random() < 0.4) room.hangUp(room.make("Tool board"), 1.85, 2.05);
  if (main && dice.random() < 0.35) room.hangUp(room.make("Whiteboard"), 1.5, 1.65);
}

// ---------------------------------------------------------------- what lies around

/** Along a wall or in a corner, by the bench if one is given. Some are just left somewhere. */
void loose(Room& room, const std::string& name, Kept bench) {
  Dice& dice = room.dice;
  const Item item = room.make(name);
  Kept thing;
  const double careless = room.wish.clutter == "tidy" ? 0.04 : room.wish.clutter == "messy" ? 0.24 : 0.13;
  if (dice.random() < careless) thing = room.onFloor(item, 30, 0.2, {}, false);
  else if (bench) {
    auto near = by(room.items[*bench], 1.7);
    near.careless = 12;
    thing = room.againstWall(item, 30, near);
    if (!thing) thing = room.againstWall(item, 30, {.corner = 0.4, .careless = 12});
  } else thing = room.againstWall(item, 40, {.corner = 0.55, .careless = 9});
  if (thing && (name == "Crate" || name == "Cardboard box") && dice.random() < 0.6) room.fill(*thing, {"Cardboard box", "Cardboard box", "Toolbox", "Paint tins"}, 3, BOXES);
}

void scatter(Room& room, double messy, const std::vector<std::pair<std::string, double>>& what, const Many& benches = {}) {
  for (const auto& [name, many] : what) for (long k = whole(many * (0.4 + 0.8 * messy) * room.dice.uniform(0.6, 1.4)); k > 0; k--)
    loose(room, name, !benches.empty() && (name == "Bin" || name == "Toolbox" || name == "Power tools") ? Kept(benches[0]) : Kept{});
}

/** Light litter on the floor: it blows about in Play. */
void strewn(Room& room, double messy, double many = 2.2) {
  Dice& dice = room.dice;
  for (long k = whole(many * messy * dice.uniform(0.3, 1.5)); k > 0; k--) {
    const std::string name = dice.choice({"Drink can", "Drink can", "Loose paper", "Loose paper", "Packet", "Cup"});
    std::optional<int> v;
    if (name == "Drink can") v = dice.choice({3, 4, 4, 0, 2});
    else if (name == "Cup") v = dice.choice({2, 3, 0});
    room.onFloor(room.make(name, v), 30, 0.3, {}, false);
  }
}

/** A spot in front of something, in its own directions. */
Spot before(const Room& room, std::size_t thing, double x, double y) {
  const Place m = room.whereIs(thing);
  return {m[0] * x + m[1] * y + m[3], m[4] * x + m[5] * y + m[7]};
}

/** A chair at a table, looking at it. side: 0 its front, 1 and 3 its ends, 2 its back. off: how far along. */
bool sit(Room& room, std::size_t thing, const char* name, double off = 0, int side = 0) {
  const Item item = room.make(name);
  const Part& part = room.partOf(room.items[thing]);
  const auto &low = part.low, &high = part.high;
  const double deep = -room.partOf(item).low[1];
  const Place m = room.whereIs(thing);
  constexpr std::array<Spot, 4> AWAY = {{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};
  const auto n = static_cast<std::size_t>(side);
  for (int k = 0; k < 4; k++) {
    const double turn = room.dice.uniform(-14, 14), out = deep + 0.02 + room.dice.uniform(0.02, 0.22) + 0.3 * std::fabs(std::sin(radians(turn)));
    const Spot at = std::array{Spot{off, low[1] - out}, Spot{high[0] + out, off}, Spot{off, high[1] + out}, Spot{low[0] - out, off}}[n];
    const Spot spot = before(room, thing, at[0], at[1]);
    const Spot away = {0.0 + m[0] * AWAY[n][0] + m[1] * AWAY[n][1], 0.0 + m[4] * AWAY[n][0] + m[5] * AWAY[n][1]};      // the way from the table to the chair
    if (room.standAt(item, spot[0], spot[1], degrees(std::atan2(-away[0], away[1])) + turn)) return true;
  }
  return false;
}

void mat(Room& room, std::optional<Spot> near = {}) { room.onFloor(room.make("Mat"), 30, 0.0, near, false); }
void racked(Room& room, const Many& racks, double messy, const Names& names) {
  for (const auto rack : racks) room.fill(rack, names, full(12 + 14 * messy), {"Cardboard box", "Crate", "Toolbox"}, HEAVY, LIGHT);
}
void filled(Room& room, const Many& hosts, const Names& names, int many, const Names& face = {}) { for (const auto host : hosts) room.fill(host, names, many, face); }

void onTheCounter(Room& room, const Made& made, double messy) {
  if (made.counter) {
    room.onTop(room.make("Kettle"), *made.counter, 80);
    if (room.dice.random() < 0.85 && !room.onTop(room.make("Microwave"), *made.counter, 80, true) && made.fridge) room.onTop(room.make("Microwave"), *made.fridge, 40, true);
    room.fill(*made.counter, {"Dishes", "Dishes", "Dishes", "Dishes", "Kitchen item", "Kitchen item", "Kitchen item", "Kitchen item", "Mug", "Mug", "Bottle"}, full(6 + 9 * messy), {"Kitchen item", "Dishes"});
  }
  if (made.fridge) room.fill(*made.fridge, {"Kitchen item", "Cardboard box", "Bottle"}, full(1 + 2 * messy), {"Kitchen item", "Cardboard box"});
}

void restMain(Room& room, const Area& a, double messy, const Made& made) {
  Dice& dice = room.dice;
  const auto& benches = made.benches;
  overhead(room, a, 2);
  for (int k = dice.choice({1, 2}); k > 0; k--) room.fromCeiling(room.make("Hanging cable"));
  const bool lit = !benches.empty() && room.onTop(room.make("Power tools", 9), benches[0], 200, true);
  for (const auto bench : benches) {
    room.onTop(room.make("Desk lamp"), bench, 60);
    room.fill(bench, {"Hand tools", "Hand tools", "Hand tools", "Hand tools", "Power tools", "Power tools", "Power tools", "Mug", "Bottle", "Bottle", "Jar", "Jar", "Paint tins", "Toolbox", "Drink can", "Cup"},
      full(9 + 12 * messy), {"Toolbox"});
  }
  racked(room, made.racks, messy, {"Cardboard box", "Cardboard box", "Cardboard box", "Crate", "Crate", "Toolbox", "Paint tins", "Paint tins", "Bucket", "Bottle", "Jar", "Power tools"});
  filled(room, made.shelves, {"Jar", "Jar", "Bottle", "Paint tins", "Mug", "Hand tools"}, full(5 + 6 * messy));
  filled(room, made.cabinets, {"Cardboard box", "Mug", "Toolbox", "Desk lamp", "Bottle", "Power tools"}, full(2 + 3 * messy), BOXES);
  if (dice.random() < 0.75) {                     // in front of a bench, or somewhere
    std::optional<Spot> near;
    if (!benches.empty() && dice.random() < 0.6) near = before(room, benches[0], 0, -0.75);
    mat(room, near);
  }
  for (const auto bench : first(benches, 2)) {    // pulled up, or pushed back a little
    const Spot near = before(room, bench, 0, -0.55);
    room.onFloor(room.make("Stool"), 40, 0.75, near, false);
  }
  onTheCounter(room, made, messy);
  const int more = !hasJob(room, "store");
  scatter(room, messy, {{"Bin", 2}, {"Toolbox", 2}, {"Crate", 2 + more}, {"Cardboard box", 3 + more}, {"Bucket", 2}, {"Paint tins", 1}, {"Power tools", 1}}, benches);
  for (long k = whole(1.5 * messy * dice.uniform(0.6, 1.4)); k > 0; k--) room.onFloor(room.make("Floor cable"), 40, 0.75, {}, false);
  strewn(room, messy, 3);
  if (!lit) room.onFloor(room.make("Power tools", 9), 200, 0, {}, false);  // by every time of day, as only that changes
}

void restStore(Room& room, const Area& a, double messy, const Made& made) {
  racked(room, made.racks, messy, {"Cardboard box", "Cardboard box", "Cardboard box", "Cardboard box", "Crate", "Crate", "Paint tins", "Paint tins", "Paint tins", "Bucket", "Jar", "Bottle", "Toolbox"});
  filled(room, made.shelves, {"Paint tins", "Paint tins", "Jar", "Bottle"}, full(4 + 6 * messy));
  filled(room, made.cabinets, {"Cardboard box", "Paint tins", "Toolbox"}, 3, BOXES);
  if (room.dice.random() < 0.5) overhead(room, a);
  scatter(room, messy, {{"Cardboard box", 4}, {"Crate", 3}, {"Paint tins", 2}, {"Bucket", 1}, {"Bin", 0.7}});
}

void restOffice(Room& room, double messy, const Made& made) {
  Dice& dice = room.dice;
  for (std::size_t n = 0; n < made.benches.size(); n++) {
    const auto desk = made.benches[n];
    const double off = dice.uniform(-0.15, 0.15);
    for (const auto& [name, x] : {std::pair{"Office chair", off}, std::pair{"Office chair", -0.35}, std::pair{"Office chair", 0.35}, std::pair{"Chair", 0.0}, std::pair{"Chair", -0.4}, std::pair{"Chair", 0.4}})
      if (sit(room, desk, name, x)) break;
    if (n == 0 || dice.random() < 0.6) {
      auto shapes = dice.sample(std::vector<int>{0, 2, 3}, 3);
      shapes.push_back(1);
      for (const int v : shapes) if (room.onTop(room.make("Computer", v), desk, 120, true)) break;
    } else if (dice.random() < 0.6) room.onTop(room.make("Computer", 4), desk, 60, true);
    room.onTop(room.make("Desk lamp"), desk, 60);
    room.fill(desk, {"Papers", "Papers", "Papers", "Papers", "Papers", "Mug", "Mug", "Bottle", "Hand tools", "Jar", "Cardboard box", "Loose paper", "Loose paper", "Drink can", "Cup"}, full(6 + 8 * messy), PAPERS);
  }
  filled(room, made.cases, {"Papers", "Papers", "Cardboard box", "Mug", "Jar", "Desk lamp"}, full(4 + 7 * messy), PAPERS);
  filled(room, made.cabinets, {"Cardboard box", "Papers", "Papers", "Mug", "Bottle", "Desk lamp"}, full(1 + 3 * messy), PAPERS);
  filled(room, made.shelves, {"Papers", "Mug", "Bottle", "Jar", "Cardboard box"}, full(3 + 5 * messy), PAPERS);
  if (dice.random() < 0.6) mat(room);
  strewn(room, messy);
  scatter(room, messy, {{"Bin", 1.3}, {"Cardboard box", 1.6}}, made.benches);
}

void restKitchen(Room& room, double messy, const Made& made) {
  Dice& dice = room.dice;
  onTheCounter(room, made, messy);
  if (made.table) {
    const auto many = static_cast<std::size_t>(dice.choice({2, 3, 4}));
    for (const auto& [side, off] : dice.sample(std::vector<std::pair<int, double>>{{0, -0.28}, {0, 0.28}, {1, 0.0}, {3, 0.0}}, many)) sit(room, *made.table, "Chair", side ? off : off * dice.uniform(0.8, 1.2), side);
    room.fill(*made.table, {"Dishes", "Dishes", "Mug", "Mug", "Kitchen item", "Papers", "Bottle", "Drink can", "Cup", "Packet"}, full(3 + 6 * messy), {"Kitchen item", "Papers"});
  } else room.againstWall(room.make("Chair"), 40, {.corner = 0.5});
  filled(room, made.shelves, {"Kitchen item", "Dishes", "Mug", "Jar"}, full(3 + 4 * messy), {"Kitchen item"});
  if (dice.random() < 0.5) mat(room);
  if (dice.random() < 0.35) { const int v = dice.range(3); room.againstWall(room.make("Mop", v), 40, {.corner = 0.8}); }
  strewn(room, messy, 1.2);
  scatter(room, messy, {{"Bin", 1.5}, {"Cardboard box", 0.8}, {"Crate", 0.5}});
}

void restBathroom(Room& room, double messy, const Made& made) {
  Dice& dice = room.dice;
  if (made.basin) for (int k = 0; k < 2; k++) room.onTop(room.make("Bathroom item"), *made.basin, 60, true, 0);
  if (made.toilet) room.onTop(room.make("Bathroom item"), *made.toilet, 60, true, -1);
  filled(room, made.shelves, {"Bathroom item"}, full(2 + 3 * messy), {"Bathroom item"});
  if (made.toilet && !room.againstWall(room.make("Mop", 3), 40, by(room.items[*made.toilet], 0.5))) room.againstWall(room.make("Mop", 3), 30);      // the brush beside it
  if (dice.random() < 0.6) { const int v = dice.range(3); room.againstWall(room.make("Mop", v), 40, {.corner = 0.9}); }
  if (dice.random() < 0.4) room.againstWall(room.make("Bucket"), 30, {.corner = 0.6});
  if (dice.random() < 0.6) room.againstWall(room.make("Bin"), 30, {.corner = 0.7});
}

void restCorridor(Room& room, const Area& a, double messy, const Made& made) {
  filled(room, made.cabinets, {"Cardboard box", "Toolbox", "Mug", "Bucket"}, full(1 + 2 * messy), BOXES);
  if (room.dice.random() < 0.6) overhead(room, a);
  if (room.dice.random() < 0.7) mat(room, room.entry);                     // where you come in
  strewn(room, messy, 1.2);
  scatter(room, messy, {{"Cardboard box", 1.2}, {"Bucket", 0.6}, {"Bin", 0.6}});
}

void rest(Room& room, const Area& a, double messy, const Made& made) {
  if (a.job == "main") restMain(room, a, messy, made);
  else if (a.job == "store") restStore(room, a, messy, made);
  else if (a.job == "office") restOffice(room, messy, made);
  else if (a.job == "kitchen") restKitchen(room, messy, made);
  else if (a.job == "bathroom") restBathroom(room, messy, made);
  else restCorridor(room, a, messy, made);
}

}  // namespace

void furnishWorkshop(Room& room) {
  const Spot range = room.wish.clutter == "tidy" ? Spot{-0.35, -0.1} : room.wish.clutter == "messy" ? Spot{0.9, 1.3} : Spot{0.45, 1.0};
  const double messy = room.dice.uniform(range[0], range[1]);
  room.shell();
  const auto& areas = room.place.areas;
  const int many = static_cast<int>(areas.size());
  const auto area = [&](int n) -> const Area& { return areas[static_cast<std::size_t>(n)]; };
  beams(room, areas[0]);
  for (int n = 0; n < many; n++) { room.enter(n); light(room, sizeOf(area(n))); }                      // lamps first: the light depends on them

  // The big things, then the way between them, and only then what lies around.
  for (int n = 0; n < many; n++) for (const auto& w : room.walls) if (w.area == n) for (const auto& h : w.holes) if (h.what == What::Opening) {
    const Place m = room.onWall(w.number, h.x, 0, 0.45);
    room.goals.push_back({m[3], m[7]});
  }
  std::vector<Made> made;
  for (int n = 0; n < many; n++) { room.enter(n); made.push_back(big(room, area(n), sizeOf(area(n)))); }
  room.walkable(room.goals, true);
  for (int n = 0; n < many; n++) {
    auto& own = made[static_cast<std::size_t>(n)];
    room.enter(n);
    onTheWalls(room, n, own);
    rest(room, area(n), messy, own);
  }
}

}  // namespace maker
