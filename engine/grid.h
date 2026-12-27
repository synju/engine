// A floor of lines, a metre apart and a stronger one every ten, to steer by where there is nothing yet.
#pragma once

#include "engine/camera.h"

namespace engine {

class Grid {
public:
  explicit Grid(Window& window);
  /** back: the colour behind it, which it fades into far away. */
  void draw(Picture& picture, const Camera& camera, float shape, Colour back) const;

private:
  Program program;
};

}  // namespace engine
