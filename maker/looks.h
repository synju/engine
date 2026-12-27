// Other woods, paints, metals and plastics for anything, and wear on cars. A look is a number, and the same one always gives the
// same. Every material says how it is made, [kind, what it needs, settings], so wood is swapped for wood and paint for paint.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "parts.h"
#include "value.h"

namespace maker {

/** What glows in it: on or off, in which colour (null for its own), how strong. */
struct Lamp { bool on = true; Value colour; double power = 1; };
/** Look 0 is as it was designed. */
std::vector<std::string> dressed(const std::string& name, int variant, const std::vector<std::string>& recipes, std::int64_t look, const std::optional<Lamp>& lamp, const Prints& prints);

}  // namespace maker
