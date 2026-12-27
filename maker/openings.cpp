#include "openings.h"

#include <span>

namespace maker {
namespace {

/** Turning: a place on the hinge, its direction and degrees. Sliding: how far each way. */
struct Move { bool turns; Triple at, axis; double most; };
constexpr Move SWING = {true, {-0.3925, 0.014, 0}, {0, 0, 1}, -92};      // into the room
constexpr Move BARN[] = {{false, {-0.92, 0, 0}, {}, 0}}, STABLE[] = {SWING, SWING}, PLAIN[] = {SWING};
constexpr Move CASEMENTS[] = {{true, {-0.545, 0.09, 0}, {0, 0, 1}, 88}, {true, {0.545, 0.09, 0}, {0, 0, 1}, -88}};
constexpr Move TOP[] = {{true, {0, 0.06, 1.17}, {1, 0, 0}, 55}}, SINGLE[] = {{true, {-0.405, 0.09, 0}, {0, 0, 1}, 88}};
constexpr Move SASH[] = {{false, {0, 0, 0.52}, {}, 0}}, SIDEWAYS[] = {{false, {-0.8, 0, 0}, {}, 0}}, SMALL[] = {{true, {0, 0.075, 0.41}, {1, 0, 0}, 38}};
constexpr int SHUTTER = 6;                        // the door that rolls up as well

std::span<const Move> movesOf(What what, int variant) {
  if (what == What::Door) {
    if (variant <= 4) return PLAIN;
    if (variant == 5) return BARN;                // it slides along its rail
    if (variant == 7) return STABLE;              // the lower and the upper half
  } else if (what == What::Window) {
    switch (variant) {
      case 0: return CASEMENTS;
      case 1: return TOP;
      case 2: return SINGLE;
      case 3: return SASH;
      case 4: return SIDEWAYS;
      case 8: return SMALL;
      default: break;
    }
  }
  return {};
}

}  // namespace

bool rolls(What what, int variant) { return what == What::RollUp || (what == What::Door && variant == SHUTTER); }
int partsOf(What what, int variant) { return 1 + static_cast<int>(rolls(what, variant) ? LIFTS.size() : movesOf(what, variant).size()); }

Place both(const Place& a, const Place& b) {
  Place out{};
  for (std::size_t i = 0; i < 3; i++) for (std::size_t j = 0; j < 4; j++)
    out[4 * i + j] = a[4 * i] * b[j] + a[4 * i + 1] * b[4 + j] + a[4 * i + 2] * b[8 + j] + (j == 3 ? a[4 * i + 3] : 0.0);
  return out;
}

Place opened(const Place& where, What what, int variant, int part, double much) {
  const Move& one = movesOf(what, variant)[static_cast<std::size_t>(part - 1)];
  if (!one.turns) return both(where, {1, 0, 0, much * one.at[0], 0, 1, 0, much * one.at[1], 0, 0, 1, much * one.at[2]});
  const double a = radians(one.most) * much, s = std::sin(a), c = 1 - std::cos(a);
  const auto [x, y, z] = one.axis;
  const std::array<double, 9> cross = {0, -z, y, z, 0, -x, -y, x, 0};
  Place m{};
  for (std::size_t i = 0; i < 3; i++) {
    for (std::size_t j = 0; j < 3; j++) {
      const double twice = cross[3 * i] * cross[j] + cross[3 * i + 1] * cross[3 + j] + cross[3 * i + 2] * cross[6 + j];
      m[4 * i + j] = (i == j ? 1.0 : 0.0) + s * cross[3 * i + j] + c * twice;
    }
    m[4 * i + 3] = one.at[i] - (m[4 * i] * one.at[0] + m[4 * i + 1] * one.at[1] + m[4 * i + 2] * one.at[2]);
  }
  return both(where, m);
}

}  // namespace maker
