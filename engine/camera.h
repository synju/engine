// Where one looks from, and flying it around by hand.
#pragma once

#include "engine/maths.h"
#include "engine/platform.h"

namespace engine {

struct Camera {
  Vec3 at{0, 0, 1.6f};
  float yaw = 0, pitch = 0;                       // radians: 0 looks along x, a quarter turn along y; pitch up is more

  Vec3 ahead() const;
  Vec3 right() const;

  /** shape: the picture's width divided by its height. */
  Eye eye(float shape) const;
  Mat4 view(float shape) const { return viewOf(eye(shape)); }
  float tall(float shape) const;                  // half the height of what is seen one metre away
};

/** Flies a camera around: hold the right mouse button and use W A S D, E or Space up, Q or Control down, Shift
 *  faster, the wheel for the speed. Controller: left stick flies, right stick looks, triggers up and down, A faster. */
class FreeFlight {
public:
  void update(Camera& camera, const Input& input, float seconds);

private:
  Vec3 speed;                                     // right, ahead, up
  float turnRight = 0, turnDown = 0;              // of the mouse, still to do
  float usual = 1.8f, fast = 5;                   // metres a second; the wheel changes the one in use
};

}  // namespace engine
