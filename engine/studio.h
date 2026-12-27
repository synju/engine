// A grey studio with four lamps, for looking at one machine from all sides.
#pragma once

#include <array>
#include <map>
#include <string>

#include "engine/machine.h"
#include "engine/maths.h"
#include "engine/platform.h"

namespace engine {

class Studio {
public:
  explicit Studio(Window& window);
  ~Studio();
  Studio(const Studio&) = delete;
  Studio& operator=(const Studio&) = delete;
  /** The finished picture, as large as the window. moment: seconds, for its screens. moved: something of it is somewhere
   *  else or new, so its shadows are too. fresh: how much each section lights up, 0 to 1, by the name of its file. */
  Texture draw(Frame& frame, const Machine& machine, const Eye& eye, double moment, bool moved, const std::map<std::string, float>& fresh);

private:
  static constexpr std::size_t LAMPS = 4;
  void fit();
  void drop();
  void shapes(Picture& picture, const Machine& machine, const Mat4& view) const;

  Window& window;
  Program near, blind, piece, glass, backdrop, creases, even, plainly, shrink, finish, smooth;
  Texture noise, nothing;
  std::array<Texture, LAMPS> dark{};
  std::array<Eye, LAMPS> lamps{};
  Texture painted, paintedDepth, resolved, early, creased, evened, open, shown, last;
  std::array<Texture, 5> glows{};
  int wide = 0, high = 0;
};

}  // namespace engine
