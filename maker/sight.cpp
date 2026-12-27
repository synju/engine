#include "sight.h"

#include "cut.h"

namespace maker {
namespace {

/** What sticks out of each kind of wall, from how low it is flat, and how wide something flat on it must be: as in plan.py. */
double sticks(int surface) { return surface == 4 ? .035 : surface == 5 ? .016 : surface == 6 ? .1 : surface == 7 ? .104 : surface == 9 ? .075 : surface == 10 ? .012 : surface == 11 ? .015 : 0.0; }
double flatAbove(int surface) { return surface == 4 ? 1.06 : surface == 5 ? 1.55 : surface == 10 ? .09 : surface == 11 ? 1.29 : 99.0; }
double leastWide(int surface) { return surface == 6 ? 99.0 : surface == 7 || surface == 9 ? .95 : 0.0; }

// Blender's own arrows are of short numbers, and where the drone hovers was worked out with those.
Flat3 plus(const Flat3& a, const Flat3& b, double much) { const auto f = static_cast<float>(much); return {a[0] + b[0] * f, a[1] + b[1] * f, a[2] + b[2] * f}; }
Flat3 unit(const Flat3& a) {
  const float over = 1.0f / static_cast<float>(norm(wide(a.data())));
  return {a[0] * over, a[1] * over, a[2] * over};
}

std::vector<double> rowsOf(const Item& item) {
  std::vector<double> rows;                       // middle, turn, size, shape: see put_many in fast.c
  for (const Piece& p : draw(item.name, item.variant, item.sizes, true).pieces) {
    const double up = p.form != Form::Rod || p.upright ? p.size[2] / 2 : 0.0;
    for (const double x : {p.at[0], p.at[1], p.at[2] + up, p.turn[0], p.turn[1], p.turn[2], p.size[0], p.size[1], p.size[2], static_cast<double>(p.form)}) rows.push_back(x);
  }
  return rows;
}

}  // namespace

Sight::Sight(const Room& of) : room(of), fast(new_room()) {
  if (!fast) throw std::runtime_error("no memory for a room");
  try {
    empty_room(fast, dice_of(room.fast));
    set_room(fast, room.wide, room.deep, room.high, room.under, room.joists);
    for (const auto& w : room.walls) {
      const std::array<double, 7> row = {w.at[0], w.at[1], static_cast<double>(turnOf(w.side)), w.length, sticks(w.surface), flatAbove(w.surface), leastWide(w.surface)};
      if (add_wall(fast, row.data()) < 0) throw std::runtime_error("too many walls for one room");
    }
    for (const auto& box : room.solids) if (add_solid(fast, box.data()) < 0) throw std::runtime_error("too many walls for one room");
    std::size_t clear = 0;
    const auto where = room.itemPlaces();
    for (std::size_t n = 0; n <= room.items.size(); n++) {
      for (; clear < room.clears.size() && room.clears[clear].before == n; clear++) { const auto& c = room.clears[clear]; keep_clear(fast, c.wall, c.x, c.z, c.wide, c.tall, c.out); }
      if (room.walked && room.walked->before == n) walk(fast, room.entry.data(), room.walked->to.data()->data(), static_cast<int>(room.walked->to.size()), WALKER, 1);
      if (n == room.items.size()) break;
      const Item& item = room.items[n];
      const double* at = &where[12 * n];
      if (item.cut) { const auto rows = rowsOf(item); put_many(fast, at, rows.data(), static_cast<int>(rows.size() / 10)); }
      else put(fast, room.partOf(item).shape, at, item.taken);
    }
    set_area(fast, room.place.areas[static_cast<std::size_t>(room.here)].box.data());
    if (!set_yard(fast, room.plot.data(), room.inner.data()->data(), static_cast<int>(room.inner.size()))) throw std::runtime_error("too many rooms for one building");
  } catch (...) { free_room(fast); throw; }
}
Sight::~Sight() { free_room(fast); }

Sight::View Sight::viewpoint() const {
  constexpr std::array<double, 6> AT = {-1, -0.6, -0.25, 0.25, 0.6, 1};
  const auto [x0, y0, x1, y1] = room.place.areas[0].box;
  const double x = (x1 - x0) / 2 - 0.4, y = (y1 - y0) / 2 - 0.4;
  const Triple middle = {room.middle[0], room.middle[1], 0}, centre = {(x0 + x1) / 2, (y0 + y1) / 2, 0};
  const auto shortened = [](const Triple& a) { return Flat3{static_cast<float>(a[0]), static_cast<float>(a[1]), static_cast<float>(a[2])}; };
  std::optional<double> best;
  View found{};
  for (const double sx : AT) for (const double sy : AT) {
    if (std::fabs(sx) != 1 && std::fabs(sy) != 1) continue;
    for (const double z : {1.55, 1.75}) {
      const Triple eye = centre + Triple{sx * x, sy * y, z};
      if (crowded(eye, 0.25) != 0 || inWall(eye, 0.1)) continue;
      Triple look = middle - (eye - middle) * 0.35;
      look[2] = 1.2;
      const Triple to = look - eye;
      const double long_ = norm(to);
      const Triple ahead = {to[0] / long_, to[1] / long_, to[2] / long_};
      Triple side = cross(ahead, {0, 0, 1});
      const double wide_ = norm(side);
      side = {side[0] / wide_, side[1] / wide_, side[2] / wide_};
      const Triple up = cross(side, ahead);
      std::vector<Triple> ways;
      for (const double a : {-0.9, -0.6, -0.3, 0.0, 0.3, 0.6, 0.9}) for (const double b : {-0.45, -0.2, 0.05, 0.3}) {
        const Triple way = ahead + side * a + up * b;
        const double far = norm(way);
        ways.push_back({way[0] / far, way[1] / far, way[2] / far});
      }
      std::vector<double> far(ways.size());
      rays(fast, eye.data(), ways.data()->data(), static_cast<int>(ways.size()), 4.5, far.data());
      for (double& d : far) d -= d < 1.1 ? 3 : 0;
      const double score = pairwise(far) / static_cast<double>(far.size());
      if (!best || score > *best) { best = score; found = {shortened(eye), shortened(look)}; }
    }
  }
  if (!best) return {shortened(middle + Triple{0, 0, room.under - 0.35}), shortened(centre + Triple{x, y, 0.8})};       // nowhere clear along the walls: high up in the middle
  return found;
}

Flat3 Sight::hover(const View& from) const {
  const Flat3 ahead = unit(plus(from.look, from.eye, -1));
  const Flat3 side = {ahead[1] * 1.0f - ahead[2] * 0.0f, ahead[2] * 0.0f - ahead[0] * 1.0f, ahead[0] * 0.0f - ahead[1] * 0.0f};
  std::optional<double> least_;
  Flat3 best{};
  for (const double far : {1.2, 1.5, 1.8}) for (const double s : {-0.45, 0.45, -0.2, 0.2}) for (const double up : {0.0, 0.12, 0.25}) {
    const Flat3 spot = plus(plus(plus(from.eye, ahead, far), side, s), {0, 0, 1}, up);
    const Triple at = wide(spot.data());
    const double bad = crowded(at, 0.4) + (inWall(at, 0.3) ? 100 : 0);
    if (!least_ || bad < *least_) { least_ = bad; best = spot; }
  }
  return best;
}

}  // namespace maker
