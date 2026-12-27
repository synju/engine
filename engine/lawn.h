// Short grass, drawn blade by blade around the camera.
#pragma once

#include "engine/room.h"

namespace engine {

class Lawn {
public:
  Lawn(Window& window, const Room& room);
  bool grows() const { return !rings.empty(); }
  Texture where() const { return places; }        // it grows
  Texture whose() const { return lights; }        // light each place gets
  int material() const { return room.about().lawn.material; }
  /** Only the squares near enough and in the picture. The program and its block 0 have been set. */
  void draw(Picture& picture, const Sight& sight) const;

private:
  struct Ring { float cell; std::uint32_t many; std::array<float, 4> reach; float thick; std::vector<std::array<int, 2>> cells; Mesh blades; };
  const Room& room;
  Texture places, lights;
  std::vector<Ring> rings;
};

}  // namespace engine
