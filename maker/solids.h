// Triangles for what is cut to size, the same ones Blender would make of it: rounded edges, texture places, the way each point looks.
#pragma once

#include <cstdint>
#include <vector>

#include "cut.h"
#include "many.h"

namespace maker {

/** How much detail something needs, and whether it is ever seen. Even ones may be moved a little to keep faces apart. */
enum class Shell : std::int8_t { Room = 1, Unseen = 2, Outside = 3, Both = 5 };

/** Three corners for each triangle: place, the way it looks, texture place, whether it is a worn edge. */
struct Soup {
  using Corner = std::array<float, 9>;
  std::vector<std::array<Corner, 3>> tri;
  std::vector<std::int32_t> slot;
  std::vector<Tri> point;                         // which corners are one point
  std::vector<Shell> shell;
  std::int32_t points = 0;
};

/** Adds the triangles of all those pieces, moved to where the thing is. slots: the number of each of its materials. */
void addSolids(Soup& to, const Drawn& drawn, const Place& where, const std::vector<std::int32_t>& slots, Shell shell);

}  // namespace maker
