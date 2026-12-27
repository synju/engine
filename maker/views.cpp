#include "views.h"

namespace maker {

// As in conditions.py: sunny when the sun is softer than nothing but sharper than 0.03, night when the view is darker than 0.1.
const std::vector<Condition>& conditions() {
  static const std::vector<Condition> all = {
    {"dusk", false, {}, true}, {"midday", true, {-0.55, -1.0, -0.85}, false}, {"moonlight", true, {-0.55, -1.0, -0.85}, true},
    {"morning", true, {-0.95, -0.7, -0.42}, false}, {"night-bulbs", false, {}, true}, {"night-strips", false, {}, true},
    {"overcast", false, {}, false}, {"street-light", false, {}, true}, {"sunset", true, {-0.6, -1.0, -0.3}, false}, {"work-light", false, {}, true}};
  return all;
}

const Condition& conditionOf(const std::string& name) {
  for (const auto& one : conditions()) if (name == one.name) return one;
  throw std::runtime_error("no such light: " + name);
}

View chooseView(Dice& dice, const Box& plot, const Condition& light, double facing, double front) {
  constexpr std::array<const char*, 8> NAMES = {"abandoned_tank_farm_03", "urban_street_01", "studio_garden", "construction_yard", "suburban_garden", "urban_courtyard_02", "canary_wharf", "wide_street_01"};
  constexpr std::array<double, 8> BEST = {0.02, 0.55, 0.5, 0.3, 0.05, 0.35, 0.45, 0.4};      // the start of the best part of each
  constexpr double SUN = 0.6;                     // where the sun is in those that show it
  const int v = light.night ? dice.choice({0, 1, 3, 4, 5, 6, 7}) : light.sunny ? dice.choice({0, 3, 4, 7}) : dice.choice({1, 3, 5, 6});
  double heading;
  if (light.sunny) {                              // the sun in the photo is where the light comes from
    const double a = radians(facing), c = std::cos(a), s = std::sin(a);
    const double x = light.way[0] * c - light.way[1] * s, y = light.way[0] * s + light.way[1] * c;
    heading = SUN + std::atan2(-y, -x) / (2 * PI);
  } else heading = BEST[static_cast<std::size_t>(v)] + 0.15 + radians(front) / (2 * PI);
  const auto [x0, y0, x1, y1] = plot;
  return {v, NAMES[static_cast<std::size_t>(v)], rest(heading, 1.0), {(x0 + x1) / 2, (y0 + y1) / 2}, hypot(x1 - x0, y1 - y0) / 2 + 12};
}

}  // namespace maker
