// The times of day a room can have, and how bright everything is then: conditions.py.
#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sums.h"

namespace maker {

struct Shining { std::optional<Triple> colour; double power; };           // no colour: the lamp's own
using Lit = std::vector<std::pair<std::string, Shining>>;                 // which kinds of lamp, and how
struct Sun { Triple way; double strength; Triple colour; double soft; };
struct TimeOfDay {
  std::string name;
  double sky;                                     // how strong
  std::optional<Triple> skyColour;                // none: that of the photo
  std::optional<Sun> sun;
  double window; Triple windowColour;             // watts per square metre
  double view; Triple viewColour;                 // how bright what is far away is
  Lit lamps;
  double exposure, outer;                         // outer: the light outside is really this many times stronger
  double looks;                                   // how bright the middle of a picture looks, by eye
  bool dark;                                      // when lamps outside are lit, if any are

  Triple openSky() const;                         // how bright it is, before outer
};
const std::vector<TimeOfDay>& timesOfDay();
/** The lamps of this time, and whether they are on. When none is, those of midday: a room keeps the light of its lamps apart, so they can be switched on. */
std::pair<Lit, bool> lampsOf(const TimeOfDay& time);

/** Every way the sun shines, and how many times stronger it is outside. */
struct SunWay { Triple way; double outer; };
const std::vector<SunWay>& sunWays();
std::size_t sunOf(const TimeOfDay& time);         // which of those this one has
/** The way the sun shines, turned to the window it comes in at (facing: degrees). */
Triple sunWay(const Triple& way, double facing);

/** The kinds of lamp whose light is kept apart. The last are screens and small lights, always on. */
constexpr const char* OTHERS = "Others";
constexpr std::size_t GROUPS = 6;
bool isLamp(const std::string& kind);
std::size_t groupOf(const std::string& kind);
const std::vector<std::string>& lampKinds();

}  // namespace maker
