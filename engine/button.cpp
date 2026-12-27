#include "engine/button.h"

#include <cmath>
#include <cstdint>

namespace engine {

namespace {
constexpr std::uint32_t FULL[] = {
#include "shaders/full.vert.inc"
};
constexpr std::uint32_t BUTTON[] = {
#include "shaders/button.frag.inc"
};
constexpr float SIZE = 52, AWAY = 20;             // how large it is and how far from the sides, before dense()
}  // namespace

std::array<int, 4> Button::area() const {
  const int size = static_cast<int>(std::lround(SIZE * window.dense())), away = static_cast<int>(std::lround(AWAY * window.dense()));
  return {window.width() - away - size, window.height() - away - size, size, size};
}

bool Button::update(const Input& input) {
  const std::array<int, 4> there = area();
  const float half = static_cast<float>(there[2]) * 0.5f;
  const bool now = !input.turn && !input.look && std::hypot(input.pointerX - static_cast<float>(there[0]) - half, input.pointerY - static_cast<float>(there[1]) - half) < half;
  const bool clicked = now && input.press, changed = clicked || now != under;
  under = now;
  if (clicked) on = !on;
  return changed;
}

void Button::draw(Frame& frame, Texture on_) {
  if (!program) program = window.program(FULL, BUTTON, {.over = Drawn::Over::Cover, .dots = window.about(on_).dots, .cornerValues = 0});
  const std::array<int, 4> there = area();
  if (there[0] < 0 || there[1] < 0) return;       // the window is smaller than the button
  const float told[4] = {static_cast<float>(there[2]), on ? 1.0f : 0.0f, under ? 1.0f : 0.0f, 0};
  frame.draw({.colour = on_, .area = there}, [&](Picture& picture) {
    picture.use(*program);
    picture.forColours(0, told, sizeof told);
    picture.draw(4);
  });
}

}  // namespace engine
