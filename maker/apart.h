// Keeps flat faces from lying in exactly the same place: a viewer would swap them from one frame to the next. As apart.py does it.
#pragma once

#include <vector>

#include "many.h"

namespace maker {

using Corners = std::array<Triple, 3>;            // where the corners of a triangle are

/** The flat faces of every part, a number for each: triangles that share an edge and look the same way are one face. */
struct Flats {
  std::vector<std::uint32_t> rows;                // which triangles lie in one
  std::vector<std::uint32_t> face;                // and in which
  std::vector<Triple> way, middle;
  std::vector<double> size;
  std::vector<std::uint32_t> order, first;        // face k has rows[order[n]] for n from first[k] to first[k + 1]
  std::size_t many() const { return size.size(); }
};
/** For every triangle a number shared by all that are connected to it. */
std::vector<std::uint32_t> islands(const std::vector<Tri>& corners, std::size_t points);
Flats flats(const std::vector<Corners>& place, const std::vector<Tri>& corners, const std::vector<char>& use);
/** Moves faces a fraction of a millimetre until none share a plane. first: triangles that must stay (walls). */
void apart(std::vector<Corners>& place, const std::vector<Tri>& corners, const std::vector<std::uint32_t>& part, const std::vector<char>& use, const std::vector<char>& first, std::size_t points);

}  // namespace maker
