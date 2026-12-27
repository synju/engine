// Simpler copies of leaves for further away. As fewer in detail.py.
#pragma once

#include "pieces.h"

namespace maker {

struct Leaves {
  struct Copy { std::vector<Tri> tri; std::vector<std::int32_t> kind, piece; };             // a corner below 0 is -1 - the number of an old point; else it is a new one
  std::array<Copy, COPIES.size()> copies;
  std::vector<std::int32_t> like;                 // of each new point: the old one it is like
  std::vector<Flat3> at;                          // and where it is
};
/** of plainer shape, then half of them and a quarter, which are larger for it. rows: which triangles are leaves; pieceOf: the piece of each of those. */
Leaves fewer(const Scene& scene, const std::vector<std::uint32_t>& rows, const std::vector<std::int32_t>& pieceOf, const Materials& materials);

}  // namespace maker
