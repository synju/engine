// The shape of a place, seen from above: which rooms it has, and how one gets from one to the next. In metres.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "dice.h"
#include "sums.h"

namespace maker {

constexpr double GAP = 0.24;                      // between two rooms: a wall for each, back to back

struct Area {
  std::string job;
  Box box{};
  std::optional<Box> gap;                         // a corner that is not part of it
  std::array<double, 4> corner{};                 // where that sticks into the room, and which way
  int surface = 0;
  std::uint64_t walls = 0;                        // which are around it, a bit each
};

/** A door between two rooms: on which wall, where its hinge is and how far it stands open. */
struct Leaf { int wall; double hinge; int way; double angle; int variant; };
struct Doorway {
  Spot at{};
  int along = 0;                                  // which way one walks through it: 0 for x, 1 for y
  double wide = 0.94, high = 2.08;
  std::optional<Leaf> leaf;
  std::vector<int> sides;                         // the walls it is a hole in
};

struct Layout {
  std::string kind;
  std::vector<Area> areas;
  std::vector<Doorway> doorways;
  std::vector<Box> voids, stubs;                  // what is not building; walls that stand in the main room
  std::vector<Triple> pillars;                    // x, y, how thick
  double wide = 0, deep = 0;
};

/** All kinds, and how often each comes. */
struct LayoutKind { const char* name; double often; };
constexpr LayoutKind LAYOUTS[] = {{"box", 1.0}, {"l-shape", 2.0}, {"two-rooms", 2.0}, {"side-rooms", 2.0}, {"corridor", 1.6}, {"divided", 2.0},
  {"kitchen-side", 2.4}, {"back-rooms", 2.0}, {"hall", 2.0}, {"hallway", 1.6}};

/** size: "small", "large" or nothing. */
Layout drawLayout(Dice& dice, const std::string& kind, double wide, double deep, const std::string& size);

/** What is left of a rectangle without some others, as rectangles. */
std::vector<Box> around(const Box& box, const std::vector<Box>& gaps);
/** The rectangles a room is made of: two when a corner of it is missing. */
std::vector<Box> roomsOf(const Area& area);

/** Which way it faces (0 to +y, 1 to +x, 2 to -y, 3 to -x), where it is, from, to, and whether the shape goes on at both ends round an inner corner. */
struct Edge { int side; double line, a, b; bool moreA, moreB; };
struct Outline { std::vector<Box> parts; std::vector<Edge> edges; };
/** All those rectangles, each larger by out, as one shape. */
Outline outline(const std::vector<Box>& boxes, double out);

}  // namespace maker
