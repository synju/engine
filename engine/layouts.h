// How the scanned pictures of the asset library may be shuffled, so a wall does not show the same patch again and again.
#pragma once

#include <array>
#include <string>
#include <vector>

namespace engine {

/** Each way a surface is drawn: a program of its own, see SURFACES in CMakeLists.txt. The last ones are drawn apart. */
enum class Surface { Scan, Loose, Rows, Upright, Tiles, Diamonds, Plain, Leaf, Petal, Grass, Paint, Board, Art, Worn, Glass, Through, Lawn, Count };

struct Layout {
  Surface surface = Surface::Scan;                // Scan: simply repeated
  float turn = 0;                                 // Loose: how far a piece may be turned, radians
  std::array<float, 2> keep{}, snap{};            // directions in which it must not be shifted; shifted by whole studs only, so many to a picture
  std::vector<int> joints{};                      // Rows: where they are, in 1024ths from the top (or left)
  float along = 0;                                // a brick's length
  int step = 1;                                   // 2: every second course is alike; 0: each stays where it is
  std::array<float, 2> many{}, from{};            // Tiles: across and down; where the first joint is, in tiles from the left and the top
};

/** That of a scanned material; one that is not known is simply repeated. */
const Layout& layoutOf(const std::string& texture);

/** The rows as a little picture of 1024 by 2, four numbers a dot. Top line: for every height, the row there (from, to,
 *  number). Bottom line: the same by number. Heights go up, as they do for the pictures. */
std::vector<float> rowMap(const Layout& layout);

}  // namespace engine
