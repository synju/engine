// What is cut to size for each room: walls, floors, roofs, sheds. Here it is still a list of boxes, rods and wedges, as
// room.py, more_room.py, outside.py, sheds.py and lines.py in the asset library draw it; solids.cpp makes triangles of it.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "dice.h"
#include "recipes.h"
#include "value.h"

namespace maker {

enum class Form { Slab, Rod, Wedge, Falling };     // the numbers put_many in fast.c knows them by; a falling wedge is highest on its left

struct Piece {
  Form form = Form::Slab;
  Triple size{}, at{};                            // at: the middle of its base, or of all of it for a rod that is not upright
  Triple turn{};                                  // degrees
  double bevel = 0;
  int slot = 0;                                   // which of the materials
  bool flow = false;                              // its texture goes on from its neighbours
  int along = -1;                                 // the axis the grain follows, or -1 for the longest
  Triple shift{};                                 // else where on the texture it was cut from
  double top = 0;                                 // of a rod: its radius there
  int sides = 0;
  bool upright = true;
};

struct Drawn { std::vector<Piece> pieces; std::vector<Recipe> materials; };

class Cut {
public:
  /** few: walls in as few boxes as there can be, for fast.c; else in straight rows, so that no seam shows in the light. */
  Cut(std::string_view words, bool few) : dice(words), few_(few) {}

  struct More { Triple turn{}; bool flow = false; int along = -1; };
  void box(const Triple& size, const Triple& at, const Recipe& material, double bevel, const More& more);
  void box(const Triple& size, const Triple& at, const Recipe& material, double bevel = 0.002) { box(size, at, material, bevel, More{}); }
  struct Round { char axis = 'z'; std::optional<double> top{}; double bevel = 0.0015; int sides = 32; std::optional<Triple> turn{}; };
  void rod(double radius, double length, const Triple& at, const Recipe& material, const Round& how);
  void rod(double radius, double length, const Triple& at, const Recipe& material) { rod(radius, length, at, material, Round{}); }
  void wedge(const Triple& size, const Triple& at, const Recipe& material, bool down = false);
  /** An upright wall. holes: left, bottom, width, height; left from its middle. */
  void panel(double width, double height, double thick, const Recipe& material, const std::vector<Box>& holes, const Triple& at);

  Dice dice;
  Drawn made;
private:
  int slotOf(const Recipe& material);
  bool few_;
};

/** The sizes a thing is made in, with what each is if nothing is said. */
class Sizes {
public:
  explicit Sizes(const Value::Dict& given) : all(given) {}
  double number(const char* name, double other) const;
  bool yes(const char* name, bool other) const;
  std::string text(const char* name, const char* other) const;
  const Value* get(const char* name) const { const Value* v = find(all, name); return v && !v->none() ? v : nullptr; }
  template <std::size_t N> std::vector<std::array<double, N>> rows(const char* name) const {
    std::vector<std::array<double, N>> out;
    if (const Value* v = get(name)) for (const auto& row : *v->list()) {
      std::array<double, N> one{};
      for (std::size_t n = 0; n < N; n++) one[n] = row.list()->at(n).number();
      out.push_back(one);
    }
    return out;
  }
private:
  const Value::Dict& all;
};

Drawn draw(const std::string& name, int variant, const Value::Dict& sizes, bool few = false);

// What draws each, by where it is: cut_inside.cpp, cut_outside.cpp, cut_sheds.cpp.
void cutWalls(Cut& m, int v, const Sizes& s);
void cutFloor(Cut& m, int v, const Sizes& s);
void cutCeiling(Cut& m, int v, const Sizes& s);
void cutOpening(Cut& m, int v, const Sizes& s);
void cutPost(Cut& m, int v, const Sizes& s);
void cutOuterWall(Cut& m, int v, const Sizes& s);
void cutGround(Cut& m, int v, const Sizes& s);
void cutKerb(Cut& m, int v, const Sizes& s);
void cutYardWall(Cut& m, int v, const Sizes& s);
void cutSkylight(Cut& m, int v, const Sizes& s);
void cutRoof(Cut& m, int v, const Sizes& s);
void cutGutter(Cut& m, int v, const Sizes& s);
void cutChimney(Cut& m, int v, const Sizes& s);
void cutShutters(Cut& m, int v, const Sizes& s);
void cutShed(Cut& m, int v, const Sizes& s);
void cutGarage(Cut& m, int v, const Sizes& s);
void cutWires(Cut& m, int v, const Sizes& s);
void cutAwning(Cut& m, int v, const Sizes& s);

}  // namespace maker
