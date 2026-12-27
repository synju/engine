// How a room is cut up for drawing: which pieces there are, where, and what can be seen from where. As detail.py.
// A viewer only draws the pieces in its picture, and of the other rooms only what shows through the holes in their walls. From further away a simpler
// copy of a piece does, see coarse.c.
#pragma once

#include <vector>

#include "scene.h"

namespace maker {

constexpr std::array<float, 3> COPIES = {0.004f, 0.012f, 0.03f};           // points this near each other become one, metres

struct Pieces {
  std::vector<std::int32_t> zone;                 // of each: the room in the order of the rooms, then outside, or -1: in a wall, seen from both sides
  std::vector<std::array<float, 6>> box;
  std::vector<std::array<std::int32_t, 2 + 2 * (1 + COPIES.size())>> rows;       // material, piece, then for all of it and each copy: from which triangle, how many
  std::size_t whole = 0;                          // how many triangles are no copies
  /** The last pieces have no shape of their own: each is an earlier one that stands elsewhere, perhaps in other colours. */
  struct Placed { std::int32_t like, lights; std::array<float, 12> to; std::int32_t from, many; };        // which one; how much further its light is; from there to here; its points
  static_assert(sizeof(Placed) == 64);
  std::vector<Placed> placed;
  std::vector<std::int32_t> starts;               // of those: where each material starts, and the end
};

/** Keeps the shape of things that are in the room more than once only for the first of them.
 *  Sorts the triangles by material and piece, and adds the simpler copies, with their points, at the end. The drone stays whole and last. */
Pieces cutUp(Scene& scene, const Things& things, const Room& room, const Materials& materials);

/** Every hole in a wall and in the ceiling, with a door in it or not: from which room, to which, the way through, lowest and highest corner. */
Value waysOf(const Room& room);

}  // namespace maker
