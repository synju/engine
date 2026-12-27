#include "engine/layouts.h"

#include <algorithm>
#include <map>

namespace engine {

namespace {
const std::map<std::string, Layout> LAYOUTS = {
  // Loose: nothing in it has to line up: turned and shifted pieces that run into each other. Rows: courses of bricks, or planks:
  // each takes another one from the picture, and the change is hidden in the joint. Tiles: each takes another one.
  {"painted_plaster_wall", {.surface = Surface::Loose, .turn = 0.5f}},
  {"peeling_painted_wall", {.surface = Surface::Loose, .turn = 0.4f}},
  {"yellow_plaster", {.surface = Surface::Loose, .turn = 3.14f}},
  {"white_rough_plaster", {.surface = Surface::Loose, .turn = 3.14f}},
  {"damaged_plaster", {.surface = Surface::Loose, .turn = 0.0f}},
  {"decrepit_wallpaper", {.surface = Surface::Loose, .turn = 0.0f}},
  {"red_plaster_weathered", {.surface = Surface::Loose, .turn = 0.2f}},
  {"dirty_concrete", {.surface = Surface::Loose, .turn = 0.15f}},
  {"concrete_floor_worn_001", {.surface = Surface::Loose, .turn = 3.14f}},
  {"concrete_floor_painted", {.surface = Surface::Loose, .turn = 3.14f}},
  {"hangar_concrete_floor", {.surface = Surface::Loose, .turn = 3.14f}},
  {"corrugated_iron_02", {.surface = Surface::Loose, .turn = 0.0f, .keep = {1.0f, 0.0f}}},
  {"rusty_painted_metal", {.surface = Surface::Loose, .turn = 0.0f, .keep = {1.0f, 0.0f}}},
  {"yard_grass", {.surface = Surface::Loose, .turn = 3.14f}},
  {"yard_soil", {.surface = Surface::Loose, .turn = 3.14f}},
  {"yard_dirt", {.surface = Surface::Loose, .turn = 3.14f}},
  {"yard_gravel", {.surface = Surface::Loose, .turn = 3.14f}},
  {"yard_asphalt", {.surface = Surface::Loose, .turn = 3.14f}},
  {"metal_plate", {.surface = Surface::Loose, .turn = 0.0f, .snap = {13.0f, 11.0f}}},
  {"factory_brick", {.surface = Surface::Rows, .joints = {63, 127, 190, 254, 319, 383, 446, 514, 578, 643, 706, 777, 835, 897, 959, 1022}, .along = 0.186f, .step = 2}},
  {"painted_brick", {.surface = Surface::Rows, .joints = {46, 93, 139, 187, 232, 281, 326, 372, 419, 467, 512, 559, 603, 649, 697, 742, 788, 834, 879, 926, 972, 1021}, .along = 0.143f, .step = 2}},
  {"red_brick_03", {.surface = Surface::Rows, .joints = {73, 144, 217, 288, 363, 437, 511, 582, 658, 731, 806, 879, 953, 1023}, .along = 0.2f, .step = 2}},
  {"brick_wall_001", {.surface = Surface::Rows, .joints = {14, 86, 158, 233, 304, 376, 452, 526, 596, 671, 744, 818, 889, 962}, .along = 0.2f, .step = 2}},
  {"concrete_brick_wall_001", {.surface = Surface::Rows, .joints = {178, 384, 777}, .along = 0.0f, .step = 0}},
  {"wood_planks", {.surface = Surface::Rows, .joints = {0, 139, 257, 380, 484, 589, 713, 817, 922}, .along = 0.0f}},
  {"wood_floor_worn", {.surface = Surface::Rows, .joints = {38, 117, 195, 274, 353, 432, 510, 589, 668, 747, 825, 904, 983}, .along = 0.0f}},
  {"old_wood_floor", {.surface = Surface::Rows, .joints = {0, 35, 70, 107, 141, 177, 212, 248, 283, 318, 353, 389, 422, 458, 493, 527, 562, 598, 633, 669, 704, 739, 774, 810, 846, 882, 917, 953, 989}, .along = 0.0f}},
  {"weathered_planks", {.surface = Surface::Upright, .joints = {62, 171, 286, 402, 516, 631, 746, 861, 974}, .along = 0.0f}},
  {"rubber_tiles", {.surface = Surface::Upright, .joints = {5, 261, 517, 773}, .along = 0.25f, .step = 0}},
  {"concrete_wall_008", {.surface = Surface::Tiles, .many = {2.0f, 2.0f}, .from = {0.53f, 0.58f}}},
  {"long_white_tiles", {.surface = Surface::Tiles, .many = {1.0f, 1.0f}, .from = {0.0f, 0.0f}}},
  {"square_tiles_03", {.surface = Surface::Tiles, .many = {18.0f, 18.0f}, .from = {0.0f, 0.0f}}},
  {"granite_tile", {.surface = Surface::Tiles, .many = {5.0f, 5.0f}, .from = {0.0f, 0.0f}}},
  {"terrazzo_tiles", {.surface = Surface::Tiles, .many = {8.0f, 8.0f}, .from = {0.0f, 0.0f}}},
  {"interior_tiles", {.surface = Surface::Diamonds}},
};
}  // namespace

const Layout& layoutOf(const std::string& texture) {
  static const Layout repeated;
  const auto found = LAYOUTS.find(texture);
  return found == LAYOUTS.end() ? repeated : found->second;
}

std::vector<float> rowMap(const Layout& layout) {
  constexpr std::size_t N = 1024;
  std::vector<float> out(N * 2 * 4), edges;
  for (const int joint : layout.joints) edges.push_back(layout.surface == Surface::Upright ? static_cast<float>(joint) / N : 1 - static_cast<float>(joint) / N);
  std::sort(edges.begin(), edges.end());
  const int many = static_cast<int>(edges.size());
  const auto row = [&](int k) {
    const int at = ((k % many) + many) % many, turn = (k - at) / many;
    const float from = edges[static_cast<std::size_t>(at)] + static_cast<float>(turn);
    return std::array{from, at + 1 < many ? edges[static_cast<std::size_t>(at) + 1] + static_cast<float>(turn) : edges[0] + static_cast<float>(turn) + 1, static_cast<float>(k), 0.0f};
  };
  for (std::size_t x = 0; x < N; x++) {
    const float height = (static_cast<float>(x) + 0.5f) / N;
    int k = -1;
    while (row(k)[1] <= height) k++;
    std::ranges::copy(row(k), out.begin() + static_cast<std::ptrdiff_t>(x * 4));
  }
  for (int k = 0; k < many; k++) std::ranges::copy(row(k), out.begin() + static_cast<std::ptrdiff_t>((N + static_cast<std::size_t>(k)) * 4));
  return out;
}

}  // namespace engine
