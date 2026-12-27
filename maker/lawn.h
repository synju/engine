// Where short grass grows and whose light it gets, for a viewer that draws its blades.
#pragma once

#include <string>

#include "scene.h"

namespace maker {

struct Lawn {
  int wide = 0, high = 0;                         // squares of light
  std::string bytes;                              // for each square the number of its light, then a byte for each small square: does grass grow there. Empty: no lawn
  static constexpr double SMALL = 0.05, WIDE = 0.3;                        // metres: the sides of both
};
/** To be asked before the scene is cut up. No blade grows through what lies on the lawn. */
Lawn lawnOf(const Scene& scene, const Room& room, const Materials& materials);

}  // namespace maker
