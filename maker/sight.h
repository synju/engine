// Where to stand in a finished room and what one sees there.
#pragma once

#include "many.h"
#include "room.h"

namespace maker {

/** The room once more in fast.c, now with what is cut to size as well: the planner itself leaves that out. */
class Sight {
public:
  explicit Sight(const Room& of);
  ~Sight();
  Sight(const Sight&) = delete;
  Sight& operator=(const Sight&) = delete;
  struct View { Flat3 eye, look; };
  /** Clear of everything, seeing far. */
  View viewpoint() const;
  /** A free spot for the drone, in sight. */
  Flat3 hover(const View& from) const;
private:
  double crowded(const Triple& spot, double reach) const { return crowding(fast, spot.data(), reach); }
  bool inWall(const Triple& spot, double reach) const { return in_wall(fast, spot.data(), reach) != 0; }
  const Room& room;
  FastRoom* fast;
};

}  // namespace maker
