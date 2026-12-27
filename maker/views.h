// The light a room can have, as far as it decides what the room looks like, and what is far away beyond its plot.
#pragma once

#include <string>
#include <vector>

#include "dice.h"

namespace maker {

struct Condition { const char* name; bool sunny; Triple way; bool night; };       // sunny: the sun gives sharp shadows, and which way it shines
/** All of them by name, the first letter first. */
const std::vector<Condition>& conditions();
const Condition& conditionOf(const std::string& name);

struct View { int variant; const char* name; double heading; Spot middle; double far; };
/** facing: degrees, the way the sun comes in. front: degrees of the wall whose view matters most. */
View chooseView(Dice& dice, const Box& plot, const Condition& light, double facing, double front);

}  // namespace maker
