#include "engine/press.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace engine {

namespace {

constexpr std::size_t DOTS = 16;                  // in a block
using Block = std::array<std::array<float, DOTS>, 3>;       // red, green and blue of its dots

/** Puts numbers of a few bits one after the other, the lowest bit first. */
struct Bits {
  std::array<std::uint64_t, 2> all{};
  int at = 0;
  void put(std::uint32_t value, int many) {
    const std::uint64_t wide = value;
    const std::size_t half = static_cast<std::size_t>(at / 64); const int shift = at % 64;
    all[half] |= wide << shift;
    if (shift + many > 64) all[1] |= wide >> (64 - shift);
    at += many;
  }
};

/** BC7, its form 6: two colours, and for each dot one of 16 steps from one to the other. */
void pressColour(const Block& block, std::uint8_t* into) {
  std::array<float, 3> middle{}, way{};
  for (std::size_t c = 0; c < 3; c++) { for (const float v : block[c]) middle[c] += v; middle[c] /= DOTS; }
  // Along which line its colours lie: the direction they differ most in.
  std::array<std::array<float, 3>, 3> with{};
  for (std::size_t a = 0; a < 3; a++) for (std::size_t b = a; b < 3; b++) {
    float sum = 0;
    for (std::size_t k = 0; k < DOTS; k++) sum += (block[a][k] - middle[a]) * (block[b][k] - middle[b]);
    with[a][b] = with[b][a] = sum;
  }
  const std::size_t most = with[0][0] > with[1][1] ? (with[0][0] > with[2][2] ? 0 : 2) : (with[1][1] > with[2][2] ? 1 : 2);
  way = with[most];
  for (int again = 0; again < 4; again++) {
    std::array<float, 3> next{};
    for (std::size_t a = 0; a < 3; a++) for (std::size_t b = 0; b < 3; b++) next[a] += with[a][b] * way[b];
    const float size = std::max({std::abs(next[0]), std::abs(next[1]), std::abs(next[2]), 1e-9f});
    for (std::size_t a = 0; a < 3; a++) way[a] = next[a] / size;
  }
  const float size = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
  for (float& one : way) one = size > 1e-6f ? one / size : 0.57735f;

  std::array<float, DOTS> along{};
  for (std::size_t k = 0; k < DOTS; k++) along[k] = (block[0][k] - middle[0]) * way[0] + (block[1][k] - middle[1]) * way[1] + (block[2][k] - middle[2]) * way[2];
  const auto [least, highest] = std::minmax_element(along.begin(), along.end());
  std::array<std::array<float, 3>, 2> ends{};
  for (std::size_t a = 0; a < 3; a++) ends[0][a] = middle[a] + way[a] * *least, ends[1][a] = middle[a] + way[a] * *highest;

  std::array<std::array<std::uint32_t, 3>, 2> kept{};
  std::array<int, DOTS> steps{};
  const auto choose = [&] {
    std::array<std::array<float, 3>, 2> real{};
    for (std::size_t e = 0; e < 2; e++) for (std::size_t a = 0; a < 3; a++) {      // seven bits; the eighth is always 1, for how solid it is
      kept[e][a] = static_cast<std::uint32_t>(std::clamp((ends[e][a] - 1) * 0.5f + 0.5f, 0.0f, 127.0f));
      real[e][a] = static_cast<float>(kept[e][a] * 2 + 1);
    }
    const std::array<float, 3> line{real[1][0] - real[0][0], real[1][1] - real[0][1], real[1][2] - real[0][2]};
    const float all = line[0] * line[0] + line[1] * line[1] + line[2] * line[2], by = all > 0 ? 15 / all : 0;
    for (std::size_t k = 0; k < DOTS; k++)
      steps[k] = static_cast<int>(std::clamp(((block[0][k] - real[0][0]) * line[0] + (block[1][k] - real[0][1]) * line[1] + (block[2][k] - real[0][2]) * line[2]) * by + 0.5f, 0.0f, 15.0f));
  };
  choose();
  // Better ends for those steps, and then the steps once more.
  float aa = 0, ab = 0, bb = 0; std::array<float, 3> ax{}, bx{};
  for (std::size_t k = 0; k < DOTS; k++) {
    const float b = static_cast<float>(steps[k]) / 15, a = 1 - b;
    aa += a * a; ab += a * b; bb += b * b;
    for (std::size_t c = 0; c < 3; c++) ax[c] += a * block[c][k], bx[c] += b * block[c][k];
  }
  if (const float whole = aa * bb - ab * ab; whole > 1e-3f) {
    for (std::size_t c = 0; c < 3; c++) ends[0][c] = (ax[c] * bb - bx[c] * ab) / whole, ends[1][c] = (bx[c] * aa - ax[c] * ab) / whole;
    choose();
  }
  if (steps[0] > 7) { std::swap(kept[0], kept[1]); for (int& one : steps) one = 15 - one; }        // the first has only three bits
  Bits bits;
  bits.put(1u << 6, 7);
  for (std::size_t c = 0; c < 3; c++) for (std::size_t e = 0; e < 2; e++) bits.put(kept[e][c], 7);
  bits.put(127, 7); bits.put(127, 7);
  bits.put(1, 1); bits.put(1, 1);
  for (std::size_t k = 0; k < DOTS; k++) bits.put(static_cast<std::uint32_t>(steps[k]), k ? 4 : 3);
  std::memcpy(into, bits.all.data(), 16);
}

/** BC4: the highest and the lowest number, and for each dot one of 8 steps between. */
void pressNumbers(const std::array<int, DOTS>& dots, std::uint8_t* into) {
  const auto [least, most] = std::minmax_element(dots.begin(), dots.end());
  const int low = *least, high = *most, span = high - low;
  std::uint64_t all = static_cast<std::uint64_t>(high) | static_cast<std::uint64_t>(low) << 8;
  if (span) for (std::size_t k = 0; k < DOTS; k++) {
    const int down = ((high - dots[k]) * 14 + span) / (2 * span);     // 0: the highest, 7: the lowest
    all |= static_cast<std::uint64_t>(down == 0 ? 0 : down == 7 ? 1 : down + 1) << (16 + 3 * k);
  }
  std::memcpy(into, &all, 8);
}

/** Half as wide and high: the mean of every four dots. */
Image half(const Image& image, std::size_t each, bool asLight) {
  static const std::array<float, 256> light = [] { std::array<float, 256> t{}; for (std::size_t k = 0; k < 256; k++) { const float v = static_cast<float>(k) / 255; t[k] = v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); } return t; }();
  static const std::array<std::uint8_t, 4096> shown = [] { std::array<std::uint8_t, 4096> t{}; for (std::size_t k = 0; k < 4096; k++) { const float v = static_cast<float>(k) / 4095; t[k] = static_cast<std::uint8_t>(255 * (v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1 / 2.4f) - 0.055f) + 0.5f); } return t; }();
  Image small{image.width / 2, image.height / 2, {}};
  const std::size_t wide = static_cast<std::size_t>(small.width), high = static_cast<std::size_t>(small.height), row = static_cast<std::size_t>(image.width) * each;
  small.dots.resize(wide * high * each);
  for (std::size_t y = 0; y < high; y++) for (std::size_t x = 0; x < wide; x++) for (std::size_t c = 0; c < each; c++) {
    const std::uint8_t* from = &image.dots[2 * y * row + 2 * x * each + c];
    std::uint8_t& to = small.dots[(y * wide + x) * each + c];
    if (asLight && c < 3) to = shown[static_cast<std::size_t>((light[from[0]] + light[from[each]] + light[from[row]] + light[from[row + each]]) * (4095.0f / 4) + 0.5f)];
    else to = static_cast<std::uint8_t>((from[0] + from[each] + from[row] + from[row + each] + 2) / 4);
  }
  return small;
}

}  // namespace

bool pressable(const Image& image, Keep keep) {
  if (image.width % 4 || image.height % 4) return false;
  if (keep == Keep::Four) for (std::size_t k = 3; k < image.dots.size(); k += 4) if (image.dots[k] != 255) return false;
  return true;
}

Pressed press(Image image, Keep keep, bool asLight) {
  Pressed all{image.width, image.height, {}};
  const std::size_t each = static_cast<std::size_t>(keep), bytes = keep == Keep::One ? 8 : 16;
  while (true) {
    const std::size_t wide = static_cast<std::size_t>(image.width), high = static_cast<std::size_t>(image.height);
    std::vector<std::uint8_t>& level = all.levels.emplace_back((wide + 3) / 4 * ((high + 3) / 4) * bytes);
    std::uint8_t* into = level.data();
    const auto place = [&](std::size_t x, std::size_t y, std::size_t k) { return std::min(y + k / 4, high - 1) * wide + std::min(x + k % 4, wide - 1); };       // beyond its sides: the last dot again
    for (std::size_t y = 0; y < high; y += 4) for (std::size_t x = 0; x < wide; x += 4, into += bytes) {
      if (keep == Keep::Four) {
        Block block;
        for (std::size_t k = 0; k < DOTS; k++) { const std::uint8_t* from = &image.dots[place(x, y, k) * 4]; for (std::size_t c = 0; c < 3; c++) block[c][k] = from[c]; }
        pressColour(block, into);
      } else for (std::size_t c = 0; c < each; c++) {
        std::array<int, DOTS> dots;
        for (std::size_t k = 0; k < DOTS; k++) dots[k] = image.dots[place(x, y, k) * each + c];
        pressNumbers(dots, into + 8 * c);
      }
    }
    if (std::min(image.width, image.height) < 8) return all;
    image = half(image, each, asLight);
  }
}

}  // namespace engine
