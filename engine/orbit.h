// Turning a thing around by hand, to look at it from all sides.
#pragma once

#include <array>
#include <functional>
#include <optional>

#include "engine/maths.h"
#include "engine/platform.h"

namespace engine {

/** The middle mouse button turns round what is under the pointer, with Shift it moves the picture, the wheel goes nearer
 *  to what is under the pointer and away from it. */
class Orbit {
public:
  /** How far the thing is that way, if it is there. */
  using Look = std::function<std::optional<float>(Vec3 from, Vec3 way)>;

  /** Looks at all of a ball from there: yaw 0 is along x, pitch up is more. Radians. */
  void start(Vec3 middle, float radius, float yaw, float pitch);
  /** Where one looks from and which way, to go on there later: x, y, z, yaw, pitch. */
  std::array<float, 5> stand() const { return {at.x, at.y, at.z, yaw_, pitch_}; }
  void stand(const std::array<float, 5>& there) { at = {there[0], there[1], there[2]}; yaw_ = there[3]; pitch_ = there[4]; }
  /** Whether the view changed. */
  bool update(const Input& input, int width, int height, float seconds, const Look& look);
  /** Goes round the middle of the thing, as if that stood on a turning stand. Radians. */
  void round(float by);
  Eye eye(float shape) const;

private:
  Vec3 ahead() const, right() const, up() const;
  Vec3 under(const Input& input, int width, int height, const Look& look) const;

  static constexpr float HALF = 0.21f;            // half the height of what is seen one metre away: a long lens, so nothing is stretched
  Vec3 at, middle;                                // where one looks from; the middle of the thing
  Vec3 around;                                    // what it turns round, or moves with
  float yaw_ = 0, pitch_ = 0, wheel = 0;          // wheel: still to go
  bool turning = false;
};

}  // namespace engine
