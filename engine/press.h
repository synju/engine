// Presses pictures into the forms a graphics card reads directly: a quarter of the memory, looking the same.
#pragma once

#include <cstdint>
#include <vector>

#include "engine/image.h"

namespace engine {

/** A picture and its smaller copies, each half as wide, in blocks of 4 by 4 dots. */
struct Pressed {
  int width = 0, height = 0;
  std::vector<std::vector<std::uint8_t>> levels;
  std::size_t bytes() const { std::size_t all = 0; for (const auto& one : levels) all += one.size(); return all; }
};

/** Whether it can be: its sides have to be whole blocks, and nothing in it see-through. */
bool pressable(const Image& image, Keep keep);
/** Four: BC7, Two: BC5, One: BC4. asLight: its dots are colours as on a screen, so the smaller copies mix them as light. */
Pressed press(Image image, Keep keep, bool asLight);

}  // namespace engine
