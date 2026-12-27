#include "engine/noise.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine {

Texture makeNoise(Window& window) {
  constexpr std::size_t CELLS = 32, FINE = 4, SIDE = CELLS * FINE;
  std::vector<float> lean(CELLS * CELLS * CELLS * 3);
  std::uint32_t seed = 7;
  for (float& one : lean) { seed = seed * 1664525u + 1013904223u; one = static_cast<float>(seed / 2147483648.0 - 1); }
  std::array<float, FINE> ease{};
  for (std::size_t k = 0; k < FINE; k++) { const float f = static_cast<float>(k) / FINE; ease[k] = f * f * f * (f * (f * 6 - 15) + 10); }
  std::vector<std::uint8_t> out(SIDE * SIDE * SIDE);
  std::size_t at = 0;
  for (std::size_t z = 0; z < SIDE; z++) for (std::size_t y = 0; y < SIDE; y++) for (std::size_t x = 0; x < SIDE; x++) {
    const std::size_t ix = x / FINE, iy = y / FINE, iz = z / FINE;
    const float fx = static_cast<float>(x % FINE) / FINE, fy = static_cast<float>(y % FINE) / FINE, fz = static_cast<float>(z % FINE) / FINE;
    float sum = 0;
    for (std::size_t c = 0; c < 8; c++) {
      const std::size_t a = c & 1, b = c >> 1 & 1, d = c >> 2, g = 3 * ((ix + a) % CELLS + CELLS * ((iy + b) % CELLS + CELLS * ((iz + d) % CELLS)));
      sum += (a ? ease[x % FINE] : 1 - ease[x % FINE]) * (b ? ease[y % FINE] : 1 - ease[y % FINE]) * (d ? ease[z % FINE] : 1 - ease[z % FINE])
        * (lean[g] * (fx - static_cast<float>(a)) + lean[g + 1] * (fy - static_cast<float>(b)) + lean[g + 2] * (fz - static_cast<float>(d)));
    }
    out[at++] = static_cast<std::uint8_t>(std::clamp(std::lround((sum * 1.15f * 0.5f + 0.5f) * 255), 0l, 255l));
  }
  const Texture made = window.texture({.width = SIDE, .height = SIDE, .dots = Dots::One, .form = Form::Solid, .layers = SIDE, .levels = 0});
  window.fill(made, out.data(), out.size());
  int level = 1;
  for (std::size_t side = SIDE / 2; side; side /= 2, level++) {           // its smaller copies: eight dots in one
    std::vector<std::uint8_t> half(side * side * side);
    const std::size_t was = side * 2;
    for (std::size_t z = 0; z < side; z++) for (std::size_t y = 0; y < side; y++) for (std::size_t x = 0; x < side; x++) {
      unsigned sum = 4;
      for (std::size_t c = 0; c < 8; c++) sum += out[(z * 2 + (c >> 2)) * was * was + (y * 2 + (c >> 1 & 1)) * was + x * 2 + (c & 1)];
      half[z * side * side + y * side + x] = static_cast<std::uint8_t>(sum / 8);
    }
    window.fill(made, half.data(), half.size(), 0, level);
    out = std::move(half);
  }
  return made;
}

}  // namespace engine
