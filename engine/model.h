// A model from a .glb file, as Blender writes them, with all it is made of in pictures.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/platform.h"

namespace engine {

struct Model {
  struct Shape { std::vector<Corner> corners; std::vector<std::uint32_t> triangles; };
  Shape solid, glass;                             // glass: what one sees through
  std::array<std::vector<std::uint8_t>, 3> pictures;            // as JPG or PNG: its colours, what of it shines, and how rough and metal it is; empty if it has none
};

/** Throws std::runtime_error with the reason. */
Model readModel(const std::string& path);

}  // namespace engine
