// How light it is around a spot: for things that move, which the stored light knows nothing of.
#pragma once

#include <array>
#include <optional>
#include <vector>

#include "engine/daylight.h"
#include "engine/movers.h"
#include "engine/solid.h"

namespace engine {

class Around {
public:
  Around(const StoredRoom& room, const Solid& solid, const Daylight& daylight);

  /** What one thing sees all around it; kept, so that each time only some of it has to be looked at anew. */
  struct Seen { std::vector<std::int64_t> met; std::vector<std::int8_t> zones; int turn = 0; };      // for each way a corner of the room, -1: nothing; and in which zone, -1: in a wall
  /** some: only one in so many ways anew. */
  void look(Seen& seen, Vec3 at, int some = 1) const;
  /** The light on each side of it, now. */
  Sides light(const Seen& seen, Vec3 at) const;
  /** What a bit of smoke or dust there gives back of all light, the same every way: for How::lit in effects.h. */
  Vec3 smoke(const Seen& seen, Vec3 at) const;
  /** Between which zones it is, by how much it sees of each: so nothing changes at once in a doorway, however wide it is. */
  Movers::Place place(const Seen& seen, Vec3 at) const;
  /** The room got other light: reads that from now on. */
  void again();
  /** What a corner of the room gets, now. */
  Vec3 at(std::uint32_t corner) const;

private:
  struct Site { std::uint32_t light; float open; bool outside; };
  Site siteOf(std::uint32_t corner) const;

  const StoredRoom& room;
  const Solid& solid;
  const Daylight& daylight;
  mutable File points; mutable std::optional<File> layers;
  std::vector<std::uint8_t> shade;
  struct Kept { std::uint32_t corner = ~0u; Site site{}; std::array<std::array<std::uint8_t, 4>, CHANNELS * 2> dots{}; };
  mutable std::vector<Kept> kept;                 // the corners looked up last, by their number
};

}  // namespace engine
