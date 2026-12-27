// Pictures from files, and to them.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace engine {

/** What to keep of each dot: red, green, blue and alpha; the first two; or one, how light it is. */
enum class Keep { Four = 4, Two = 2, One = 1 };

struct Image {
  int width = 0, height = 0;
  std::vector<std::uint8_t> dots;                 // the lowest row first, as pictures are laid on models
};

/** Reads a JPG or PNG. widest: a wider JPG is read at half its size, a quarter or an eighth, which is quicker as well;
 *  0 for as it is. Throws std::runtime_error with the reason. */
Image readImage(const std::string& path, int widest = 0, Keep keep = Keep::Four);

/** The same of what is in such a file. name: for the reason. */
Image readImage(const std::string& name, const std::vector<std::uint8_t>& bytes, int widest, Keep keep);

/** Four bytes a dot, the top row first; how solid it is, is left out. */
void writePng(const std::string& path, int width, int height, std::span<const std::uint8_t> dots);

}  // namespace engine
