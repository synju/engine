#include "times.h"

#include <algorithm>

namespace maker {
namespace {

constexpr Triple WARM = {1.0, 0.72, 0.42}, COOL = {0.84, 0.93, 1.0};
constexpr Triple PHOTO = {0.342, 0.434, 0.569};   // how bright the photographed sky is, without its sun
constexpr double NIGHT = 0.055;

}  // namespace

const std::vector<TimeOfDay>& timesOfDay() {
  static const std::vector<TimeOfDay> all = [] {
    const Triple night = {0.3, 0.45, 1};
    const Shining own = {{}, 1};
    std::vector<TimeOfDay> t = {
      {"morning", 0.8, {}, Sun{{-0.95, -0.7, -0.42}, 7.0, {1, 0.76, 0.52}, 0.01}, 34, {0.84, 0.92, 1}, 1.0, {1, 0.92, 0.82}, {}, 1.4, 30, 0.16, false},
      {"midday", 1.0, {}, Sun{{-0.55, -1.0, -0.85}, 7.0, {1, 0.9, 0.76}, 0.009}, 58, {0.8, 0.9, 1}, 1.3, {1, 1, 1}, {{"Strip light", own}, {"Bare bulb", own}, {"Desk lamp", own}}, 1.3, 40, 0.17, false},
      {"overcast", 0.9, Triple{0.75, 0.82, 0.9}, Sun{{-0.55, -1.0, -0.85}, 2.2, {1, 0.97, 0.93}, 0.03}, 75, {0.86, 0.93, 1}, 1.0, {0.86, 0.93, 1}, {}, 1.2, 30, 0.16, false},
      {"sunset", 0.5, Triple{1, 0.78, 0.72}, Sun{{-0.6, -1.0, -0.3}, 7.0, {1, 0.45, 0.17}, 0.012}, 20, {1, 0.8, 0.74}, 0.55, {1, 0.68, 0.5}, {{"Desk lamp", own}}, 1.5, 14, 0.17, false},
      {"dusk", 0.06, Triple{0.35, 0.5, 1}, {}, 5, {0.32, 0.48, 1}, 0.07, {0.36, 0.52, 1}, {{"Desk lamp", {WARM, 4}}, {"Bare bulb", {WARM, 6}}}, 2.9, 4, 0.062, true},
      {"night-bulbs", 0.004, night, {}, 0.15, night, 0.008, {0.4, 0.55, 1}, {{"Bare bulb", {WARM, 8}}, {"Desk lamp", {WARM, 4}}}, 3.3, 3, NIGHT, true},
      {"night-strips", 0.004, night, {}, 0.1, night, 0.008, {0.4, 0.55, 1}, {{"Strip light", {COOL, 5}}}, 2.3, 3, NIGHT, true},
      {"work-light", 0.002, night, {}, 0.05, night, 0.004, {0.4, 0.55, 1}, {{"Power tools", {Triple{1, 0.95, 0.88}, 6}}}, 2.2, 3, NIGHT, true},
      {"moonlight", 0.01, night, Sun{{-0.55, -1.0, -0.85}, 0.35, {0.55, 0.7, 1}, 0.01}, 0.9, {0.4, 0.56, 1}, 0.006, {0.36, 0.52, 1}, {}, 5.0, 35, NIGHT, true},
      {"street-light", 0.004, Triple{0.3, 0.4, 0.9}, Sun{{-0.45, -1.0, -0.5}, 0.8, {1, 0.5, 0.12}, 0.03}, 0.8, {1, 0.52, 0.16}, 0.006, {1, 0.55, 0.22}, {}, 4.6, 40, NIGHT, true}};
    // By moonlight and street light the lamps outside are off, or there would be none of that left.
    for (std::size_t n = 4; n < 8; n++) for (const char* kind : {"Outside lamp", "Yard lamp"}) t[n].lamps.push_back({kind, {WARM, 1}});
    return t;
  }();
  return all;
}

Triple TimeOfDay::openSky() const {
  const Triple c = skyColour.value_or(PHOTO);
  return {sky * c[0], sky * c[1], sky * c[2]};
}

std::pair<Lit, bool> lampsOf(const TimeOfDay& time) {
  if (!time.lamps.empty()) return {time.lamps, true};
  Lit out = timesOfDay()[1].lamps;
  if (time.dark) for (const char* kind : {"Outside lamp", "Yard lamp"}) out.push_back({kind, {WARM, 1}});
  return {out, false};
}

const std::vector<SunWay>& sunWays() {
  static const std::vector<SunWay> all = [] {
    std::vector<SunWay> out;
    for (const auto& t : timesOfDay()) if (t.sun && std::none_of(out.begin(), out.end(), [&](const SunWay& s) { return s.way == t.sun->way; })) out.push_back({t.sun->way, t.outer});
    return out;
  }();
  return all;
}
std::size_t sunOf(const TimeOfDay& time) {
  const auto& all = sunWays();
  return static_cast<std::size_t>(std::find_if(all.begin(), all.end(), [&](const SunWay& s) { return s.way == time.sun->way; }) - all.begin());
}
Triple sunWay(const Triple& way, double facing) {
  const double a = radians(facing);
  return {way[0] * std::cos(a) - way[1] * std::sin(a), way[0] * std::sin(a) + way[1] * std::cos(a), way[2]};
}

const std::vector<std::string>& lampKinds() {
  static const std::vector<std::string> all = {"Strip light", "Bare bulb", "Desk lamp", "Power tools", "Outside lamp", "Yard lamp"};
  return all;
}
bool isLamp(const std::string& kind) { return std::find(lampKinds().begin(), lampKinds().end(), kind) != lampKinds().end(); }
std::size_t groupOf(const std::string& kind) {    // those outside are always on together
  return kind == OTHERS ? 5 : std::min<std::size_t>(static_cast<std::size_t>(std::find(lampKinds().begin(), lampKinds().end(), kind) - lampKinds().begin()), 4);
}

}  // namespace maker
