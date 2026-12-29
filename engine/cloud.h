// Points measured somewhere in a room, any number up to a limit, drawn as small dots in the air: what a scanner found.
#pragma once

#include <cstdint>
#include <unordered_set>
#include <vector>

#include "engine/maths.h"
#include "engine/platform.h"

namespace engine {

class Cloud {
public:
  static constexpr int WIDE = 256, HIGH = 64, SHEET = WIDE * HIGH;       // dots of each layer of its texture; points.glsl knows them too

  /** cell: only one point is kept in each cube that large, m; 0: all of them. sheets: so many times SHEET points at most, then the oldest go. */
  Cloud(Window& window, float cell, int sheets);
  ~Cloud();
  Cloud(const Cloud&) = delete;
  Cloud& operator=(const Cloud&) = delete;

  void clear();
  /** These two touch nothing but the points themselves: another thread may do it, but not beside anything else here. */
  void add(Vec3 at);
  /** What is new goes to the graphics card, before the picture is drawn. */
  void send();
  int many() const { return sent; }
  Texture texture() const { return points; }

  /** How they look: large: m from a point's middle to its edge; far: from there on they are blue, close to `from` orange. */
  float large = 0.006f, far = 6;
  float covers;                                   // m around a point that is full, for what hides what in a picture of the points alone; cell at first
  Vec3 from;

private:
  struct Dot { float x, y, z, more; };
  Window& window;
  Texture points;
  float cell;
  std::vector<Dot> dots;
  std::vector<std::uint64_t> cubes;               // of each dot, 0 for none
  std::vector<char> stale;                        // sheets that changed
  std::unordered_set<std::uint64_t> taken;
  std::size_t next = 0;
  int full = 0, sent = 0;
};

}  // namespace engine
