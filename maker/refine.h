// Makes a surface ready to be lit: cut finely enough to hold the light, equal points joined, and where the light of each is measured.
// As prepare in fine.py does it, but only for what is cut to size: the ready made things have been through it already.
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "many.h"
#include "solids.h"

namespace maker {

using Row9 = std::array<float, 9>;                // place, normal, texture place, edge
using Row7 = std::array<float, 7>;

/** All about one thing, or about the building; the same as the files fine_*.npy, see fine.py. */
struct Detailed {
  std::span<const Row9> point;
  std::span<const Tri> tri;                       // cut finely
  std::span<const std::uint8_t> slot, probeSlot;
  std::span<const std::int32_t> spot, site;       // which spot of light each point has, and where that is measured
  std::span<const Row7> probe, face;              // there: place, way, how large; flat faces: way, middle, reach
};
struct Made {
  std::vector<Row9> point;
  std::vector<Tri> tri;
  std::vector<std::uint8_t> slot, probeSlot;
  std::vector<std::int32_t> spot, site;
  std::vector<Row7> probe, face;
  Detailed view() const { return {point, tri, slot, probeSlot, spot, site, probe, face}; }
};

Made prepare(Soup soup);

}  // namespace maker
