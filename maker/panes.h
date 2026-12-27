// Where the light of windows falls on flat things, as a fine picture: the shadows of chairs, bottles and boxes in it. As panes.py.
// Before the light is worked out: which triangles lie on a flat surface, and where that is in the picture.
#pragma once

#include <vector>

#include "scene.h"

namespace maker {

class Charts {
public:
  static constexpr int WIDE = 4096;               // dots in a row
  Charts(const Scene& scene, const Things& things, const std::vector<char>& fit);
  /** Gives each surface points and spots of light of its own, where it shares them with something round. */
  void apart(Scene& scene) const;
  /** The place of a point in the picture, 0 to 1. Always on the surface itself. */
  std::array<float, 2> place(const float* spot, std::int32_t chart) const;

  using Row = std::array<double, 16>;             // corner, both sides, way (3 each); first column, first row, columns, rows
  std::vector<Row> box;
  int high = 0;
private:
  std::vector<std::uint32_t> rows;                // the triangles that are on one
  std::vector<std::int32_t> on;                   // and on which
};

}  // namespace maker
