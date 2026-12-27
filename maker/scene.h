// Everything in the room put together: the building, the things in it and the drone. First which things and where, then their triangles in one.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "building.h"
#include "fine.h"
#include "materials.h"
#include "room.h"
#include "sight.h"

namespace maker {

/** What decides how light at a doorway looks on something: see Doorways. */
enum class Sort : std::uint8_t { Building, Door, Other };

/** One thing in the room. Its shape is kept once, and used wherever it stands. */
struct Thing {
  std::string name;                               // empty for the building
  Detailed data;
  Place at{};
  std::vector<std::int32_t> kinds;                // the numbers of its materials
  Block box{};                                    // what it lies within
  Sort sort() const { return name.empty() ? Sort::Building : name == "Door" || name == "Door leaf" || name == "Roll-up door" ? Sort::Door : Sort::Other; }
};

/** Which things, not yet their triangles. The first is the building, the last the drone. */
struct Things {
  Building building;
  std::size_t buildingPoints = 0;                 // how many of the points in Scene are its own, the first
  std::vector<Thing> all;
  Materials materials;
  Value::List loose, hangs;                       // light things that move in Play, and what swings: see live.py
  std::string looseBytes;                         // what loose.bin holds
  Sight::View from{};
  Flat3 hover{};
};
Things thingsOf(Room& room, const Fine& fine);

/** All triangles in one. */
struct Scene {
  std::vector<Row9> points;
  std::vector<Tri> triangles;
  std::vector<std::int32_t> kindOf;               // of each triangle: its material
  std::vector<std::int32_t> whose;                // and its thing
  std::vector<std::int32_t> lightOf;              // of each point: where its light is measured
  std::vector<Sort> sortOf;                       // and what kind of thing it is of
  std::vector<Row7> probe;                        // those places: where, which way, how large
  std::vector<std::int32_t> probeKind;
  std::vector<Sort> probeSort;
  std::vector<std::int32_t> chart;                // of each point: the flat surface it is on, or -1; see panes.h
  std::size_t droneTri = 0, droneSite = 0, droneEnd = 0;
};
Scene joined(const Things& things);
/** Moves some of the places where light is measured: to the inside of panes, garages and sheds. */
void settle(Scene& scene, const Room& room, const Materials& materials);

/** Which places are outside of the rooms. Rows of place and way. */
class Outdoors {
public:
  explicit Outdoors(const Room& of);
  bool operator()(const float* spot) const;
private:
  struct Rect { Box box; std::size_t area; };
  std::vector<Rect> rooms;
  std::vector<std::array<float, 4>> shafts;
  std::size_t areas;
  float high;
  double top;                                     // of what is on the ceilings of the rooms
};
/** Which places are a door to outside or the sides of its opening. Those are as bright as things on the side one looks from: no line between indoors and
 *  outdoors runs across them. */
class Doorways {
public:
  explicit Doorways(const std::vector<Way>& openings);
  bool operator()(const float* spot, Sort sort) const;
private:
  std::vector<Way> all;
};

Place turnBack(const Place& at);                  // the way back, for how things are turned: the first 3 of each row

}  // namespace maker
