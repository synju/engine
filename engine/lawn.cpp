#include "engine/lawn.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace engine {

namespace {
constexpr std::size_t AT_ONCE = 480;              // squares in one go, see squares in lawn.vert
struct Told { std::array<float, 4> box, reach; float side, size, tall, wide, thick, many, spare[2]; std::array<std::array<float, 2>, AT_ONCE> squares; };
}  // namespace

Lawn::Lawn(Window& window, const Room& room_) : room(room_) {
  const StoredRoom& about = room.about();
  const StoredRoom::Lawn& lawn = about.lawn;
  if (lawn.tall <= 0 || lawn.material < 0) return;
  const int wide = lawn.wide * lawn.fine, high = lawn.high * lawn.fine;
  const std::size_t coarse = static_cast<std::size_t>(lawn.wide) * static_cast<std::size_t>(lawn.high) * 4;
  const std::vector<std::uint8_t> bytes = about.lawnPlaces();
  if (bytes.size() < coarse + static_cast<std::size_t>(wide) * static_cast<std::size_t>(high)) return;
  lights = window.texture({.width = lawn.wide, .height = lawn.high, .dots = Dots::Number});
  window.fill(lights, bytes.data(), coarse);
  places = window.texture({.width = wide, .height = high, .dots = Dots::One});
  window.fill(places, &bytes[coarse], static_cast<std::size_t>(wide) * static_cast<std::size_t>(high));

  // A dense ring close by, and one of fewer, broader blades that takes over from it, as far as everything else is whole.
  const float far = std::max(room.whole(), 5.5f), dense = far > 5.5f ? 4 : 1.7f;
  rings = {{0.4f, 2000, {-2, -1, dense, dense * 1.9f}, 1, {}, {}}, {0.8f, 2100, {dense * 0.8f, dense * 1.7f, far, far + 5.5f}, 1.9f, {}, {}}};
  const float step = lawn.side / static_cast<float>(lawn.fine), x0 = about.plot[0], y0 = about.plot[1];
  for (Ring& ring : rings) {
    std::vector<std::uint32_t> triangles;
    for (std::uint32_t k = 0; k < ring.many; k++) for (const std::uint32_t n : {0u, 1u, 3u, 0u, 3u, 2u, 2u, 3u, 4u}) triangles.push_back(n + 5 * k);
    ring.blades = window.mesh({}, triangles);
    const auto cell = [&](float v) { return static_cast<int>(std::floor(v / ring.cell)); };
    const auto fine = [&](float v, int most) { return std::clamp(static_cast<int>(std::floor(v / step)), 0, most); };
    for (int j = cell(y0); j <= cell(y0 + static_cast<float>(high) * step); j++) for (int i = cell(x0); i <= cell(x0 + static_cast<float>(wide) * step); i++) {
      const float left = static_cast<float>(i) * ring.cell - x0, low = static_cast<float>(j) * ring.cell - y0;
      bool any = false;
      for (int v = fine(low, high); !any && v < fine(low + ring.cell + step, high); v++) for (int u = fine(left, wide); !any && u < fine(left + ring.cell + step, wide); u++)
        any = bytes[coarse + static_cast<std::size_t>(v) * static_cast<std::size_t>(wide) + static_cast<std::size_t>(u)] > 0;
      if (any) ring.cells.push_back({i, j});
    }
  }
}

void Lawn::draw(Picture& picture, const Sight& sight) const {
  const StoredRoom& about = room.about();
  const float side = about.lawn.side, wide = static_cast<float>(about.lawn.wide) * side, high = static_cast<float>(about.lawn.high) * side;
  for (const Ring& ring : rings) {
    Told told{{about.plot[0], about.plot[1], 1 / wide, 1 / high}, ring.reach, side, 1, about.lawn.tall, ring.cell, ring.thick, static_cast<float>(ring.many), {}, {}};
    told.size = about.grassSize;
    // A square further out has fewer blades, always the first ones of the lot (see blade.z in lawn.vert): the rest is not even asked for.
    const auto rise = [](float a, float b, float v) { const float t = std::clamp((v - a) / (b - a), 0.0f, 1.0f); return t * t * (3 - 2 * t); };
    constexpr std::size_t PARTS = 10;
    std::array<std::vector<std::array<float, 2>>, PARTS> squares;
    for (const auto& [i, j] : ring.cells) {
      const float x = static_cast<float>(i) * ring.cell, y = static_cast<float>(j) * ring.cell;
      const float far = length(Vec3{x + ring.cell / 2, y + ring.cell / 2, 0} - sight.at), round = ring.cell * 0.72f + 0.1f;
      if (far - round > ring.reach[3] || far + round < ring.reach[0] || !within({{x - 0.1f, y - 0.1f, -0.05f}, {x + ring.cell + 0.1f, y + ring.cell + 0.1f, about.lawn.tall + 0.1f}}, sight.view)) continue;
      const float most = rise(ring.reach[0], ring.reach[1], far + round) * (1 - rise(ring.reach[2], ring.reach[3], far - round));
      if (most > 0) squares[std::min(static_cast<std::size_t>(most * PARTS), PARTS - 1)].push_back({static_cast<float>(i), static_cast<float>(j)});
    }
    picture.use(ring.blades);
    for (std::size_t part = 0; part < PARTS; part++) {
      const std::uint32_t blades = (ring.many * static_cast<std::uint32_t>(part + 1) + 9) / static_cast<std::uint32_t>(PARTS);
      for (std::size_t from = 0; from < squares[part].size(); from += AT_ONCE) {
        const std::size_t many = std::min(AT_ONCE, squares[part].size() - from);
        std::copy_n(squares[part].begin() + static_cast<std::ptrdiff_t>(from), many, told.squares.begin());
        picture.forCorners(1, &told, sizeof told);
        picture.draw(0, blades * 9, static_cast<std::uint32_t>(many));
      }
    }
  }
}

}  // namespace engine
