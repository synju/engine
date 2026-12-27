// A room that is done: all a viewer needs, still in memory. store.cpp writes the same files as live.py.
#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "fine.h"
#include "pieces.h"
#include "room.h"

namespace maker {

struct Finished {
  std::vector<Row9> points;                       // place, normal, texture place, edge
  std::vector<std::int32_t> lightOf;              // whose light each has
  std::vector<std::array<float, 2>> inShade;      // its place in shade
  std::vector<Tri> triangles;                     // all of them, then the simpler copies
  Pieces pieces;
  std::vector<unsigned char> light, shade, ground;
  std::string lawn, loose;                        // as in the files; lawn empty for none
  std::string about;                              // room.json
  bool rough = false;                             // only its light is not as good yet as it will be: about says so too
  std::vector<std::pair<std::string, std::string>> pictures;               // where each is, and its name in the folder
  Value::Dict sums;                               // its light and how much of everything it has
  double placed = 0, lit = 0;                     // seconds it took to put things in, and to light it
};

/** Told now and then what is being done: the same as say in live.py. */
using Told = std::function<void(const Value::Dict&)>;
/** name: what the room is called. early: if given, it gets the room some seconds in, with a rough light in the part one starts in and
 *  a hint of it elsewhere; then, with first false, what is different once that part has its real light. What is given back is what is different when all
 *  of it has, for relight. */
using Early = std::function<void(const Finished&, bool first)>;
Finished build(const Parts& parts, const Fine& fine, const Wish& wish, const std::string& name, const Told& told, const Early& early = {});

/** Writes it to a folder. What was there is replaced, but only once all is written, and never something that is no room. */
void store(const Finished& room, const std::string& folder);
/** Gives a room that is there in a rough light its real one. Whoever has it open goes on reading what was there. */
void relight(const Finished& room, const std::string& folder);

}  // namespace maker
