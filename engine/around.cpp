#include "engine/around.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace engine {

namespace {

constexpr std::size_t WAYS = 96, KEPT = 16384;
constexpr float FAR = 12, BACK = 0.45f;           // m; about how much of the light things give back

/** Two to the power of the fourth byte of a light, less 136. */
const std::array<float, 256> POWERS = [] { std::array<float, 256> made{}; for (int k = 0; k < 256; k++) made[static_cast<std::size_t>(k)] = std::exp2(static_cast<float>(k - 136)); return made; }();

const std::array<Vec3, WAYS>& ways() {
  static const std::array<Vec3, WAYS> all = [] {
    std::array<Vec3, WAYS> made{};
    for (std::size_t k = 0; k < WAYS; k++) { const float z = 1 - static_cast<float>(2 * k + 1) / WAYS, r = std::sqrt(1 - z * z), a = static_cast<float>(k) * 2.399963f; made[k] = {r * std::cos(a), r * std::sin(a), z}; }
    return made;
  }();
  return all;
}
float side(Vec3 way, std::size_t k) { const float v = k < 2 ? way.x : k < 4 ? way.y : way.z; return std::max(k % 2 ? -v : v, 0.0f); }

}  // namespace

Around::Around(const StoredRoom& room_, const Solid& solid_, const Daylight& daylight_)
    : room(room_), solid(solid_), daylight(daylight_), points(room_.points), layers(std::in_place, room_.lightFile()), shade(room_.shadeWide ? room_.shade() : std::vector<std::uint8_t>{}), kept(KEPT) {}

void Around::again() {
  layers.emplace(room.lightFile());
  if (room.shadeWide) shade = room.shade();
  for (Kept& one : kept) one.corner = ~0u;
}

Around::Site Around::siteOf(std::uint32_t corner) const {
  const std::uint64_t many = room.corners();
  const auto [at, one] = room.point(corner);
  float edge = 0, site = 0, spot[2] = {};
  const auto read = [&](std::uint64_t from, void* into, std::size_t bytes) { std::memcpy(into, points.open().subspan(from, bytes).data(), bytes); };
  read(many * 32 + at * 4, &edge, 4); read(many * 36 + at * 4, &site, 4);
  Site found{static_cast<std::uint32_t>(site + 0.5f) + static_cast<std::uint32_t>(one ? one->lights : 0), 0, edge > 1.5f && edge < 3.5f};
  if (!shade.empty()) {
    read(many * 40 + at * 8, spot, 8);
    const auto x = std::min(static_cast<std::size_t>(spot[0] * static_cast<float>(room.shadeWide)), static_cast<std::size_t>(room.shadeWide - 1)), y = std::min(static_cast<std::size_t>(spot[1] * static_cast<float>(room.shadeHigh)), static_cast<std::size_t>(room.shadeHigh - 1));
    found.open = static_cast<float>(shade.at(y * static_cast<std::size_t>(room.shadeWide) + x)) / 255;
  }
  return found;
}

Vec3 Around::at(std::uint32_t corner) const {
  Kept& one = kept[(corner * 2654435761u >> 16) % KEPT];
  const std::size_t own = static_cast<std::size_t>(room.channels), all = static_cast<std::size_t>(room.lightLayers);
  if (one.corner != corner) {
    one.site = siteOf(corner);
    for (std::size_t k = 0; k < all && k < one.dots.size(); k++) std::memcpy(one.dots[k].data(), layers->open().subspan(room.lightLayer(static_cast<int>(k)) + std::uint64_t{one.site.light} * 4, 4).data(), 4);
    one.corner = corner;
  }
  const LightNow& now = daylight.now();
  Vec3 day, lamps;
  for (std::size_t k = 0; k < all && k < one.dots.size(); k++) {
    const auto& dot = one.dots[k];
    const float power = POWERS[dot[3]] * (k < own ? 1 : one.site.open);
    const Vec3 v{(static_cast<float>(dot[0]) + 0.5f) * power, (static_cast<float>(dot[1]) + 0.5f) * power, (static_cast<float>(dot[2]) + 0.5f) * power};
    day = day + v * now.day[k < own ? k : k - own];
    if (k < own) lamps = lamps + v * now.bulbs[k];
  }
  if (one.site.outside) { day = day * now.skyOut; lamps = lamps * now.lampOut; }
  return day + lamps;
}

Movers::Place Around::place(const Seen& seen, Vec3 at) const {
  std::vector<int> much(room.zones.size(), 0);
  for (const std::int8_t zone : seen.zones) if (zone >= 0) much[static_cast<std::size_t>(zone)]++;
  const int here = daylight.zoneAt(at);
  int one = 0, other = -1;
  for (int k = 1; k < static_cast<int>(much.size()); k++) if (much[static_cast<std::size_t>(k)] > much[static_cast<std::size_t>(one)]) one = k;
  if (!much[static_cast<std::size_t>(one)]) return {std::max(here, 0), std::max(here, 0), 0, here >= room.areas ? 1.0f : 0.0f};
  for (int k = 0; k < static_cast<int>(much.size()); k++) if (k != one && (other < 0 || much[static_cast<std::size_t>(k)] > much[static_cast<std::size_t>(other)])) other = k;
  if (other < 0) other = one;
  // From well inside, what is seen through a door is in the picture of the room already.
  const float a = static_cast<float>(much[static_cast<std::size_t>(one)]), b = other == one ? 0 : static_cast<float>(much[static_cast<std::size_t>(other)]), t = std::clamp((b / (a + b) - 0.1f) / 0.8f, 0.0f, 1.0f), part = t * t * (3 - 2 * t);
  return {one, other, part, (one >= room.areas ? 1 - part : 0) + (other >= room.areas ? part : 0)};
}

void Around::look(Seen& seen, Vec3 at, int some) const {
  if (seen.met.size() != WAYS) { seen.met.assign(WAYS, -1); seen.zones.assign(WAYS, -1); some = 1; }
  seen.turn = (seen.turn + 1) % some;
  for (std::size_t k = static_cast<std::size_t>(seen.turn); k < WAYS; k += static_cast<std::size_t>(some)) {
    const auto met = solid.ray(at, ways()[k], FAR);
    seen.met[k] = met ? static_cast<std::int64_t>(met->point) : -1;
    seen.zones[k] = static_cast<std::int8_t>(met ? daylight.zoneAt(at + ways()[k] * std::max(met->far - 0.03f, 0.0f)) : static_cast<int>(room.zones.size()) - 1);
  }
}

Vec3 Around::smoke(const Seen& seen, Vec3 at_) const {
  constexpr float PART = 0.5f / 3.14159f;         // half of what a white wall would
  const LightNow& now = daylight.now();
  Vec3 sum{};
  for (const Vec3 one : light(seen, at_)) sum += one * (1.0f / 6);
  // And what comes straight from the lamps and the sun.
  for (const Lamp& one : room.lamps) {
    const Vec3 much = now.bulbs[static_cast<std::size_t>(1 + room.suns + one.group)];
    if (much.x + much.y + much.z <= 0 || !holds(one.reach, at_)) continue;
    const Vec3 to = one.at - at_; const float far = std::max(length(to), 0.2f); const Vec3 way = to * (1 / far);
    if (solid.free(at_, way, far) < far - 0.25f) continue;       // the lamp itself is in the way too
    const float part = way.x * way.x * (way.x >= 0 ? one.low.x : one.high.x) + way.y * way.y * (way.y >= 0 ? one.low.y : one.high.y) + way.z * way.z * (way.z >= 0 ? one.low.z : one.high.z);
    sum += one.colour * much * (part * PART / (far * far));
  }
  if (now.sunOn && solid.free(at_, now.sunWay * -1, 60) >= 60) sum += now.sunColour * (PART * (daylight.zoneAt(at_) + 1 == static_cast<int>(room.zones.size()) ? now.outer : 1));
  return sum;
}

Sides Around::light(const Seen& seen, Vec3 at_) const {
  const LightNow& now = daylight.now();
  const bool open = daylight.zoneAt(at_) == static_cast<int>(room.zones.size()) - 1;
  const Vec3 sky = open ? now.day[0] * now.skyOut * (1 / BACK) : Vec3{};
  const float most = 40 * std::max(now.usualLight, now.usualOut);
  Sides sum{}; std::array<float, 6> share{};
  for (std::size_t k = 0; k < seen.met.size(); k++) {
    Vec3 one = seen.met[k] < 0 ? sky : at(static_cast<std::uint32_t>(seen.met[k]));
    one = {std::min(one.x, most), std::min(one.y, most), std::min(one.z, most)};
    for (std::size_t s = 0; s < 6; s++) if (const float much = side(ways()[k], s); much > 0) { sum[s] = sum[s] + one * (much * BACK); share[s] += much; }
  }
  for (std::size_t s = 0; s < 6; s++) if (share[s] > 0) sum[s] = sum[s] * (1 / share[s]);
  return sum;
}

}  // namespace engine
