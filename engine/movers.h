// Things that move in a room, or could: where they are, what light they get, and what they give.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "engine/cloud.h"
#include "engine/room.h"
#include "engine/solid.h"

namespace engine {

/** Light on each of six sides: x, -x, y, -y, z, -z. */
using Sides = std::array<Vec3, 6>;

class Movers {
public:
  static constexpr std::size_t BEAMS = 2, SPOTS = 8, DARK = 16, SWAYS = 4;

  /** What it mirrors: two zones, and how much of the second; and how far it is in the light of the yard, 0 to 1. See Around::place. */
  struct Place { int one = 0, other = 0; float part = 0, outside = 0; };
  struct One {
    std::size_t shape = 0;
    Vec3 at; Turn turn{1, 0, 0, 0, 1, 0, 0, 0, 1};
    Sides light{}; Place place{};
    bool shown = true, clear = true;              // clear: also what is see-through of it
    bool beams = true;                            // stands in the way of beams: not what they come from
  };
  /** Something flat and square that glows, or the blur of something spinning. Ball, Rod: pointers, not things; one that faces the eye is seen as such. */
  enum class Kind { Glow, Spins, Ball, Rod };
  struct Mark { Vec3 at, right, up; Vec3 colour; Kind kind = Kind::Glow; float turned = 0, seen = 1; };
  /** A light that shines one way. light: candela, in the measure of the room's light; focus: how much of it goes to the middle. */
  struct Beam { Vec3 at, way, up, light; float focus = 1, edge = 0, full = 0, near = 0.05f, wide = 1, reach = 14; };       // edge, full: cosines; wide: tangent of half its picture; reach: m, only for spots
  struct Ball { Vec3 at; float radius; };         // stands in for something that moves where lamps would have to be drawn anew

  /** A shape for the graphics card, with its middle at 0. */
  std::size_t shape(Window& window, const StoredRoom& about, const StoredRoom::Chunk& chunk);
  /** A look that is not one of the room's. Parts of a chunk ask for it by the number this gives. */
  struct Own { Surface surface = Surface::Plain; Paint paint; std::array<Texture, 3> pictures; };       // as in Material: colours, bumps (Worn: what shines) and roughness
  int look(const Own& one) { own.push_back(one); return -static_cast<int>(own.size()); }
  std::vector<Own> own;
  /** Colours in place of their own, for the parts of shapes that name one. */
  std::array<std::optional<Vec3>, 8> dyes;

  /** Something of the room that hangs and was bumped: how far it leans over around where it is fixed, radians. low: its lowest point. */
  struct Sway { Vec3 pivot; float wide, x, y, low; };

  std::vector<One> all;
  std::vector<Sway> sways;                        // SWAYS at most
  std::vector<Mark> marks;
  std::vector<Beam> beams;                        // BEAMS at most
  std::vector<Beam> spots;                        // SPOTS at most: beams in which nothing casts a shadow. They just end where they reach
  std::vector<Ball> dark;                         // DARK at most
  const Cloud* cloud = nullptr;                   // points to show in the room; it has to stay
  bool moved = true;                              // since it was last drawn; Look puts it back

  const std::vector<int>& materials() const { return used; }
  Box around(const One& one) const;
  /** What the shaders are told of one. */
  struct Body { Mat4 body; std::array<std::array<float, 4>, 6> six; float outside, one, other, part; };
  static Body body(const One& one);

  void shapes(Picture& picture, const Mat4& view, bool forBeams = false) const;
  /** begin and programs as in Room; Moving: which program is for a surface. */
  void surfaces(Picture& picture, const Room& room, const Mat4& view, bool glass, const std::function<void(Surface)>& begin) const;

private:
  struct Shape { Mesh mesh; std::vector<StoredRoom::Part> parts; std::uint32_t solid = 0; float size = 0; };
  std::vector<Shape> kept;
  Surface surfaceOf(int material) const { return material < 0 ? own[static_cast<std::size_t>(-1 - material)].surface : about_->materials[static_cast<std::size_t>(material)].surface; }
  std::vector<int> used;
  const StoredRoom* about_ = nullptr;
};

}  // namespace engine
