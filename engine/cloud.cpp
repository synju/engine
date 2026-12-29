#include "engine/cloud.h"

#include <algorithm>
#include <cmath>

namespace engine {

Cloud::Cloud(Window& window_, float cell_, int sheets) : covers(cell_), window(window_), cell(cell_), dots(static_cast<std::size_t>(sheets) * SHEET), cubes(dots.size(), 0), stale(static_cast<std::size_t>(sheets), 0) {
  points = window.texture({.width = WIDE, .height = HIGH, .dots = Dots::Numbers, .form = Form::Layers, .layers = sheets});
  if (cell > 0) taken.reserve(dots.size() * 2);
}
Cloud::~Cloud() { window.drop(points); }

void Cloud::clear() {
  next = 0; full = sent = 0;
  taken.clear();
  std::fill(cubes.begin(), cubes.end(), 0);
}

void Cloud::add(Vec3 at) {
  std::uint64_t cube = 0;
  if (cell > 0) {
    const auto part = [&](float one) { return static_cast<std::uint64_t>(static_cast<std::int64_t>(std::floor(one / cell)) + (1 << 20)) & 0x1fffff; };
    cube = part(at.x) << 42 | part(at.y) << 21 | part(at.z);
    if (!taken.insert(cube).second) return;
    if (cubes[next]) taken.erase(cubes[next]);    // the oldest makes room
    cubes[next] = cube;
  }
  dots[next] = {at.x, at.y, at.z, 0};
  stale[next / SHEET] = 1;
  full = std::max(full, static_cast<int>(next) + 1);
  next = (next + 1) % dots.size();
}

void Cloud::send() {
  for (std::size_t k = 0; k < stale.size(); k++) if (stale[k]) {
    window.fill(points, &dots[k * SHEET], SHEET * sizeof(Dot), static_cast<int>(k));
    stale[k] = 0;
  }
  sent = full;
}

}  // namespace engine
