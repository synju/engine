// The building itself: everything that is cut to size for this room, ready to be lit.
#pragma once

#include "materials.h"
#include "refine.h"
#include "room.h"

namespace maker {

struct Building { Made made; std::vector<std::int32_t> kinds; };          // kinds: the numbers of its materials

Building buildingOf(const Room& room, Materials& materials);

}  // namespace maker
