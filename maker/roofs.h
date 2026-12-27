// The shapes of roofs, for a building of any outline, and the sizes of fences: only numbers. One plane, or two that meet in
// a ridge, lie over the whole building. A roof is worked out with its slopes along y; the building is turned to fit.
#pragma once

#include <array>
#include <cmath>
#include <string>
#include <string_view>

#include "sums.h"

namespace maker {

constexpr double PANEL = 2.0;                     // metres: the length fences come in
constexpr double LEAF = 1.6;                      // how wide a gate is saved
constexpr std::array<std::string_view, 12> FENCES = {"boards", "pickets", "slats", "old boards", "sheets", "palisade", "railings", "mesh", "panels", "stones", "tall slats", "bars"};

enum class Roofing { Flat, Lean, Gable };         // lean rises from low to high, gable from both to the middle
constexpr const char* nameOf(Roofing kind) { return kind == Roofing::Flat ? "flat" : kind == Roofing::Lean ? "lean" : "gable"; }
struct RoofShape { Roofing kind = Roofing::Flat; double slope = 0, low = 0, high = 0; };      // low, high: where the walls' faces are

/** How much higher the underside is there than where the lowest wall meets it. */
inline double rise(const RoofShape& s, double y) {
  return s.slope * (s.kind == Roofing::Flat ? 0.0 : s.kind == Roofing::Lean ? y - s.low : std::min(y - s.low, s.high - y));
}

/** What is left over of a number of quarters, 0 to 3. */
constexpr int quarter(int n) { return ((n % 4) + 4) % 4; }
/** A spot, turned a number of quarters to the left. */
inline Spot turned(Spot p, int quarters) {
  for (int n = quarter(quarters); n > 0; n--) p = {-p[1], p[0]};
  return p;
}
inline Box turnedBox(const Box& b, int quarters) {
  const Spot p = turned({b[0], b[1]}, quarters), q = turned({b[2], b[3]}, quarters);
  return {std::min(p[0], q[0]), std::min(p[1], q[1]), std::max(p[0], q[0]), std::max(p[1], q[1])};
}

}  // namespace maker
