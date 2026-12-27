// A random room while it is being thought up: what it looks like, not yet its triangles. The same number always gives the same
// room, so the order in which the dice are thrown is part of it: never throw in between, or change the order of two throws.
#pragma once

#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "dice.h"
#include "fitting.h"
#include "layouts.h"
#include "openings.h"
#include "parts.h"
#include "roofs.h"
#include "value.h"
#include "views.h"

namespace maker {

/** What is asked for; empty for any. size: "small" or "large". clutter: "tidy" or "messy". garden: "bare", "part" or "garden".
 *  upkeep: "neat", "lived-in" or "overgrown". */
struct Wish { std::string kind, seed, condition, size, clutter, layout, garden, upkeep; };

constexpr double THICK = 0.12;                    // of a wall; between two rooms there are two
constexpr double SKIN = 0.10;                     // the outer layer of the building's walls
constexpr double FACE = THICK + SKIN;             // from the face in the room to the one outside
constexpr double EAVES = 0.10;                    // how far above the ceiling the roof starts
constexpr double WALKER = 0.28;                   // half as wide as a walkway
constexpr double NOWHERE = std::numeric_limits<double>::quiet_NaN();
constexpr std::array<double, 2> HEIGHTS = {2.7, 3.2};                    // rooms are one of these
constexpr int SMALL_WINDOW = 8;                   // the one for a bathroom
enum { BACK, RIGHT, FRONT, LEFT };                // the way a wall is at
constexpr std::array<int, 4> TURNS = {0, -90, 180, 90};                  // and how it is turned for that
constexpr int turnOf(int side) { return TURNS[static_cast<std::size_t>(side)]; }
inline const std::vector<double>& widths() {      // rooms come in these, so what runs along them can be ready made
  static const std::vector<double> all = {4.5, 4.75, 5.0, 5.25, 5.5, 5.75, 6.0, 6.25, 6.5};
  return all;
}

/** Something in the room. cut: made to size, so there is no ready made piece; else its number among those in fast.c. */
struct Item {
  std::string name;
  int variant = 0;
  std::int64_t look = 0;
  Value::Dict sizes;
  Place at{};
  int piece = -1;
  bool cut = false, taken = false;                // taken: nothing else fits there
  int wall = -1;                                  // the one it is fixed to, and how far along
  double along = 0;
};
/** The number of a thing, or nothing if it did not fit. */
using Kept = std::optional<std::size_t>;

struct Hole { double x, low, wide, tall; What what; int which; };         // which: its shape, or the number of its doorway
struct Wall {
  int side = 0, number = 0, area = 0;
  double line = 0, length = 0;                    // where its face is
  Spot ends{}, at{};                              // from, to; its middle
  bool outer = false;
  std::vector<Hole> holes;
  int surface = -1;
};

/** What a hole in the building is for: middle, the way it faces, how wide and high. */
struct Way { Triple at; Spot way, size; bool down = false; };            // down: one in the roof
/** Between two rooms, for light: which way, where, from, to, a doorway from, to, and its height. */
struct Screen { int flat; double line, a, b, from, to, high; };
struct Skylight { Box box; int variant; double much; };
struct Shelter { Box box; double high, top, open; };                      // another building one can fly into

/** One straight outer wall, for what hangs on it. inner: is there an inner corner at that end. */
struct Face {
  struct Out { double middle, low, wide, tall; What what; int which; double much; };
  int side = 0;
  double line = 0;
  int way = 1;                                    // the way it faces along its axis
  Spot ends{};
  std::array<bool, 2> inner{};
  std::vector<Out> holes;
  std::vector<std::array<double, 4>> taken;       // in use: from, to, low, high
};

/** Where to stand something, see against_wall in fast.c. */
struct Against { std::optional<std::uint64_t> walls{}; double near = NOWHERE, spread = 0.5, corner = 0.0, careless = 0.0; bool careful = true; };

class Room {
public:
  Room(const Parts& ready, const Wish& what);
  ~Room();
  Room(const Room&) = delete;
  Room& operator=(const Room&) = delete;

  std::string json() const;                       // all of it: see about.cpp

  std::vector<double> itemPlaces() const;         // where each item is, 12 numbers each: 3 rows of 4

  // ---- choosing things
  std::int64_t newLook() { return dice.random() < 0.3 ? 0 : dice.range(1, 1000000); }
  std::vector<int>& usedOf(const std::string& name);
  /** A shape not used yet, or the least used. but: not that one. */
  int pick(const std::string& name, int but = -1);
  Item make(const std::string& name, std::optional<int> variant = {}, std::optional<std::int64_t> look = {}, Value::Dict sizes = {});
  const Part& partOf(const Item& item) const { return parts.of(item.name, item.variant, item.sizes); }
  const Part& partOf(const std::string& name, int variant) const { return parts.of(name, variant); }

  // ---- placing: each gives the number of the item
  std::size_t putAt(Item item, const Place& where);                       // without checking for space
  void cutToSize(const std::string& name, int variant, std::int64_t look, const Place& where, Value::Dict sizes);
  Kept againstWall(Item item, int tries = 60, const Against& where = {});
  /** Something big, that can be walked up to and leaves the way to everything else open. */
  Kept furniture(const Item& item, int tries = 60, double front = 0.45, const Against& where = {});
  Kept hangUp(Item item, double low, double high, std::optional<int> wall = {}, double near = NOWHERE, int tries = 50, double spread = 0.3);
  Kept onFloor(Item item, int tries = 50, double edge = 0.75, std::optional<Spot> near = {}, bool careful = true);
  Kept standAt(Item item, double x, double y, double turn);
  Kept onTop(Item item, std::size_t host, int tries = 40, bool face = false, int level = 0);
  Kept fromCeiling(Item item, int tries = 50, bool edge = false);
  bool walkable(const std::vector<Spot>& to, bool mark = false);
  /** low, upper: what goes on the lower and on the upper half of it. face: what looks to the front. */
  void fill(std::size_t host, const std::vector<std::string>& names, int many, const std::vector<std::string>& face = {}, const std::vector<std::string>& low = {}, const std::vector<std::string>& upper = {});
  Place whereIs(std::size_t item) const;          // also for what fast.c found a place for
  Place onWall(int k, double x, double z, double out = 0.0) const;
  Spot openSpot(int area) const;                 // the place in a room that is furthest from its walls
  void enter(int area);                           // from now on things are put in this room
  void block(const Block& box) { solids.push_back(box); if (add_solid(fast, box.data()) < 0) throw std::runtime_error("too many walls for one room"); }

  const Parts& parts;
  const Wish wish;
  Dice dice;
  FastRoom* fast;
  std::vector<Item> items;
  std::vector<std::pair<std::string, std::vector<int>>> used;

  std::string condition;
  double facing = 0;
  View view{};
  Layout place;
  std::vector<Wall> walls;
  double wide = 0, deep = 0, high = 0, under = 0, top = 0;
  int joists = 0, here = 0;
  RoofShape roofed;
  int quarters = 0, cover = 0;                    // how the roof is turned and what lies on it
  std::vector<Skylight> skylights;
  std::vector<Way> windows, doors, ways;          // where light comes in; all doors to outside; open doors and windows
  std::vector<int> windowWalls;
  std::vector<std::pair<Triple, Block>> hidden, between;                  // inside of walls, and the way out
  std::vector<Screen> screens;
  std::vector<Spot> goals;                        // where one must be able to walk
  struct Much { int wall; double x, much; };
  std::vector<Much> much;                         // how far open each door and window is
  std::vector<Block> solids, blocks;              // where nothing can be put; what a camera cannot go through
  std::vector<Shelter> sheds;
  std::vector<Box> inner;                         // each room with half its walls
  Spot middle{}, entry{}, doorstep{};
  struct Door { int wall; double x, wide; } door{};
  Box plot{};
  Triple reach{};
  double lawnTall = 0;
  std::vector<Box> lawn;

  /** What else happened in fast.c, and before which item: so that another room can be made the same. */
  struct Clear { std::size_t before; int wall; double x, z, wide, tall, out; };
  std::vector<Clear> clears;
  struct Walked { std::size_t before; std::vector<Spot> to; };
  std::optional<Walked> walked;
  std::uint64_t first = 0;                        // what the dice of fast.c started with

  // ---- shell.cpp and what it is made of
  void shell();
  void keepClear(int k, double x, double z, double w, double tall, double out);
  double alongOf(const Wall& wall, const Spot& spot) const;
  double spotOf(const Wall& wall, double x) const;

private:
  Kept keep(Item&& item, int piece, const Place* where = nullptr, bool taken = true);
  Kept fixed(Item&& item, int piece);
  int shapeOf(const Item& item) const { return partOf(item).shape; }

  // walls.cpp: shell.cpp uses these
  int wall(int side, double line, double a, double b, int area, bool outer = false);
  void wallsOf(int area);
  void addStubs();
  std::vector<double> split(const Wall& wall) const;                      // where walls that stand in the room meet this one
  bool cut(int k, Spot size, double low, What what, int which, double edge);
  bool windowsIn(int k, int many, const std::vector<int>& kinds, double head, double edge = 0.35);
  void openWalls();
  void surfaces();
  void floors(int floor);
  void behind(const Wall& wall);
  bool isStub(const Wall& wall) const;
  void trims();
  std::vector<Box> gaps() const;                  // where the ceiling is left out

  // doors.cpp
  std::optional<Leaf> innerDoor(const Doorway& d);
  void hangDoor(const Doorway& d, double out);
  double hangIn(What what, int v, const Place& where);
  void doorway(int k, double x, double w, double h, int v, double open);
  void bigDoorway(int k, double x, double w, double h, int v, double open);
  void dayThrough(int k, double x, double w, double h, double open, bool rolled);
  void glazed(int k, double x, double z, double w, double h, int v, double open);

  // roof.cpp
  void roofShape();
  void lookUp();
  void putSkylights();
  /** Returns where the drainpipes are: which face, and how far along. */
  std::vector<std::pair<std::size_t, double>> roof(const std::vector<Box>& rooms, std::vector<Face>& faces);
  void skin();
};

inline Way wayAt(const Place& m, const Spot& size) { return {{m[3], m[7], m[11]}, {-m[1], -m[5]}, size}; }
/** The way a wall looks, as an arrow with one number that is not nought. */
inline Triple arrow(int side, double way) { Triple t{}; for (double& n : t) n = way * 0.0; t[static_cast<std::size_t>(1 - side % 2)] = way; return t; }

/** What stands in a workshop, room by room: workshop.cpp. */
void furnishWorkshop(Room& room);

}  // namespace maker
