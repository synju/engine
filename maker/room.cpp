#include "room.h"

namespace maker {
namespace {
constexpr int DRAWN = 0;                          // not taken: walls, doors and what stands outside
}

Room::Room(const Parts& ready, const Wish& what) : parts(ready), wish(what), dice("room " + what.kind + " " + what.seed), fast(new_room()) {
  try {
    first = dice.bits(64);
    empty_room(fast, first);
    std::vector<std::string> lights;
    for (const auto& one : conditions()) lights.emplace_back(one.name);
    const auto drawn = dice.choice(lights);
    condition = wish.condition.empty() ? drawn : wish.condition;
    const Condition& light = conditionOf(condition);
    if (wish.kind == "Workshop") furnishWorkshop(*this);
    else throw std::runtime_error("no such room: " + wish.kind);
    const int side = dice.choice(windowWalls);
    facing = turnOf(side) + dice.uniform(-14, 14);                         // the sun comes in at one of the windows
    view = chooseView(dice, plot, light, facing, 90 + turnOf(windowWalls.front()));
  } catch (...) { free_room(fast); throw; }
}
Room::~Room() { free_room(fast); }

// ---------------------------------------------------------------- choosing things

std::vector<int>& Room::usedOf(const std::string& name) {
  for (auto& [one, many] : used) if (one == name) return many;
  return used.emplace_back(name, std::vector<int>(static_cast<std::size_t>(parts.count(name)))).second;
}

int Room::pick(const std::string& name, int but) {
  const auto& many = usedOf(name);
  int low = std::numeric_limits<int>::max();
  for (std::size_t v = 0; v < many.size(); v++) if (static_cast<int>(v) != but) low = std::min(low, many[v]);
  std::vector<int> left;
  for (std::size_t v = 0; v < many.size(); v++) if (many[v] == low && static_cast<int>(v) != but) left.push_back(static_cast<int>(v));
  return dice.choice(left);
}

Item Room::make(const std::string& name, std::optional<int> variant, std::optional<std::int64_t> look, Value::Dict sizes) {
  const int v = variant ? *variant : pick(name);
  usedOf(name).at(static_cast<std::size_t>(v))++;
  Item item;
  item.name = name; item.variant = v; item.sizes = std::move(sizes);
  item.look = look ? *look : newLook();
  return item;
}

// ---------------------------------------------------------------- placing

Kept Room::keep(Item&& item, int piece, const Place* where, bool taken) {
  if (piece < 0) return {};
  item.piece = piece; item.taken = taken;
  if (where) item.at = *where;                    // else it is asked of fast.c at the end
  items.push_back(std::move(item));
  return items.size() - 1;
}

Kept Room::fixed(Item&& item, int piece) {
  const auto kept = keep(std::move(item), piece);
  if (kept) { items[*kept].wall = wall_of(fast); items[*kept].along = along_of(fast); }
  return kept;
}

std::size_t Room::putAt(Item item, const Place& where) {
  const int shape = shapeOf(item);
  return *keep(std::move(item), put(fast, shape, where.data(), DRAWN), &where, false);
}

void Room::cutToSize(const std::string& name, int variant, std::int64_t look, const Place& where, Value::Dict sizes) {
  usedOf(name).at(static_cast<std::size_t>(variant))++;
  Item item;
  item.name = name; item.variant = variant; item.look = look; item.sizes = std::move(sizes); item.at = where; item.cut = true;
  items.push_back(std::move(item));
}

Kept Room::againstWall(Item item, int tries, const Against& w) {
  const int shape = shapeOf(item);
  const std::uint64_t which = w.walls ? *w.walls : place.areas[static_cast<std::size_t>(here)].walls;
  return fixed(std::move(item), against_wall(fast, shape, which, w.near, w.spread, w.corner, w.careless, w.careful, tries));
}

bool Room::walkable(const std::vector<Spot>& to, bool mark) {
  if (mark) walked = Walked{items.size(), to};
  static const Spot none{};
  return !walk(fast, entry.data(), to.empty() ? none.data() : to.front().data(), static_cast<int>(to.size()), WALKER, mark);
}

Kept Room::furniture(const Item& item, int tries, double front, const Against& where) {
  const Part& part = partOf(item);
  for (int k = 0; k < 4; k++) {
    const auto kept = againstWall(item, tries, where);
    if (!kept) return {};
    const Place m = onWall(items[*kept].wall, items[*kept].along, 0, part.high[1] - part.low[1] + front);
    auto to = goals;
    to.push_back({m[3], m[7]});
    if (walkable(to)) { goals = std::move(to); return kept; }
    undo(fast);
    items.pop_back();
  }
  return {};
}

Kept Room::hangUp(Item item, double low, double high_, std::optional<int> on, double near, int tries, double spread) {
  const int shape = shapeOf(item);
  const std::uint64_t which = on ? std::uint64_t{1} << *on : place.areas[static_cast<std::size_t>(here)].walls;
  return fixed(std::move(item), hang(fast, shape, low, high_, which, near, spread, tries));
}
Kept Room::onFloor(Item item, int tries, double edge, std::optional<Spot> near, bool careful) {
  const int shape = shapeOf(item);
  return keep(std::move(item), on_floor(fast, shape, near ? near->data() : nullptr, edge, careful, tries));
}
Kept Room::standAt(Item item, double x, double y, double turn) {
  const int shape = shapeOf(item);
  return keep(std::move(item), stand(fast, shape, x, y, turn));
}
Kept Room::onTop(Item item, std::size_t host, int tries, bool face, int level) {
  const int shape = shapeOf(item);
  return keep(std::move(item), on_top(fast, shape, items[host].piece, face, level, tries));
}
Kept Room::fromCeiling(Item item, int tries, bool edge) {
  const int shape = shapeOf(item);
  return keep(std::move(item), from_ceiling(fast, shape, edge, tries));
}

void Room::fill(std::size_t host, const std::vector<std::string>& names, int many, const std::vector<std::string>& face, const std::vector<std::string>& low, const std::vector<std::string>& upper) {
  const auto in = [](const std::string& name, const std::vector<std::string>& all) { return std::find(all.begin(), all.end(), name) != all.end(); };
  for (int k = 0; k < many; k++) {
    const auto name = dice.choice(names);
    onTop(make(name), host, 25, in(name, face), in(name, low) - in(name, upper));
  }
}
Place Room::whereIs(std::size_t item) const {
  if (items[item].cut) return items[item].at;
  const auto many = static_cast<std::size_t>(pieces(fast));
  std::vector<Place> where(many);
  std::vector<int> shape(many);
  places(fast, where.front().data(), shape.data());
  return where.at(static_cast<std::size_t>(items[item].piece));
}

// ---------------------------------------------------------------- walls

Place Room::onWall(int k, double x, double z, double out) const {
  Place m{};
  on_wall(fast, k, x, z, out, m.data());
  return m;
}
void Room::keepClear(int k, double x, double z, double w, double tall, double out) {
  clears.push_back({items.size(), k, x, z, w, tall, out});
  keep_clear(fast, k, x, z, w, tall, out);
}
void Room::enter(int area) {
  here = area;
  set_area(fast, place.areas[static_cast<std::size_t>(area)].box.data());
}
/** How far along the wall a spot is, from its middle. */
double Room::alongOf(const Wall& w, const Spot& spot) const {
  const auto n = static_cast<std::size_t>(w.side % 2);
  const double off = spot[n] - w.at[n];
  return w.side == BACK || w.side == LEFT ? off : -off;
}
/** The other way round: x or y in the room of a place on a wall. */
double Room::spotOf(const Wall& w, double x) const { return w.at[static_cast<std::size_t>(w.side % 2)] + (w.side == BACK || w.side == LEFT ? x : -x); }

}  // namespace maker
