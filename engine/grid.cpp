#include "engine/grid.h"

#include <cstdint>

namespace engine {

namespace {
constexpr std::uint32_t CORNERS[] = {
#include "shaders/grid.vert.inc"
};
constexpr std::uint32_t COLOURS[] = {
#include "shaders/grid.frag.inc"
};
}  // namespace

Grid::Grid(Window& window) : program(window.program(CORNERS, COLOURS, {.dots = Dots::Plain})) {}

void Grid::draw(Picture& picture, const Camera& camera, float shape, Colour back) const {
  const struct { Mat4 view; float eye[4]; } place{camera.view(shape), {camera.at.x, camera.at.y, camera.at.z, 0}};
  const float look[4] = {back.r, back.g, back.b, 1};
  picture.use(program);
  picture.forCorners(0, &place, sizeof place);
  picture.forColours(0, look, sizeof look);
  picture.draw(4);
}

}  // namespace engine
