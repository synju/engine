#include "building.h"

#include <algorithm>

#include "looks.h"

namespace maker {
namespace {

// What cloth over a window comes in. None near black: from below, in its own shadow, that is a hole in the picture.
constexpr std::array<Triple, 6> AWNINGS = {{{0.66, 0.2, 0.13}, {0.27, 0.5, 0.35}, {0.3, 0.44, 0.64}, {0.76, 0.62, 0.4}, {0.72, 0.71, 0.66}, {0.74, 0.52, 0.2}}};

Shell shellOf(const std::string& name) {
  constexpr std::array<const char*, 8> OUTSIDE = {"Outer wall", "Ground", "Kerb", "Yard wall", "Roof", "Gutter", "Chimney", "Shutters"};
  if (name == "Skylight" || name == "Shed" || name == "Garage") return Shell::Both;
  return std::find(OUTSIDE.begin(), OUTSIDE.end(), name) != OUTSIDE.end() ? Shell::Outside : Shell::Room;
}

/** Its materials with the look it has in this room. */
std::vector<Recipe> materialsOf(const Item& item, const std::vector<Recipe>& own, const Prints& prints) {
  std::vector<Recipe> out = own;
  if (item.look) {
    std::vector<std::string> texts;
    for (const auto& one : own) texts.push_back(one.text);
    out.clear();
    for (const auto& text : dressed(item.name, item.variant, texts, item.look, {}, prints)) out.push_back(recipeOf(text));
  }
  if (item.name == "Awning") {                    // a rail, the cloth, for a striped one the light stripes, its arms
    Dice dice("awning " + std::to_string(item.look));
    out.at(1) = plain({"awning", AWNINGS[dice.below(AWNINGS.size())], 0.85}, {{"bump", 0.3}, {"grain", 300}});
    if (item.variant == 0) out.at(2) = plain({"awning light", Triple{0.7, 0.68, 0.62}, 0.85}, {{"bump", 0.3}, {"grain", 300}});
  }
  return out;
}

/** Whether a triangle is on the outside of the rooms: the back of a wall and so on. */
bool unseen(const std::array<Soup::Corner, 3>& t, const Room& room) {
  Flat3 middle{}, away{};
  for (std::size_t k = 0; k < 3; k++) { middle[k] = (t[0][k] + t[1][k] + t[2][k]) / 3; away[k] = (t[0][3 + k] + t[1][3 + k] + t[2][3 + k]) / 3; }
  const std::array<double, 2> half = {room.wide / 2, room.deep / 2};
  for (std::size_t n = 0; n < 2; n++) for (const float s : {-1.0f, 1.0f}) if (static_cast<double>(middle[n] * s) > half[n] + 0.002 && away[n] * s > 0.7f) return true;
  if (middle[2] < -0.002f && away[2] < 0.7f) return true;
  if (middle[2] > static_cast<float>(room.high + 0.002) && away[2] > -0.3f) return true;
  const Triple way = wide(away.data());
  const auto within = [&](const Triple& low, const Triple& high) {
    for (const auto& p : t) for (std::size_t k = 0; k < 3; k++) if (!(p[k] > low[k] && p[k] < high[k])) return false;
    return true;
  };
  for (const auto& [inward, box] : room.hidden) { // and all that is inside a wall between two rooms
    Triple low{}, high{};
    for (std::size_t k = 0; k < 3; k++) { low[k] = box[k] - 0.002 + (inward[k] < 0 ? 0.022 : 0); high[k] = box[3 + k] + 0.002 - (inward[k] > 0 ? 0.022 : 0); }
    if (within(low, high) && dot(way, inward) < 0.5) return true;
  }
  for (const auto& [out, box] : room.between)     // and between the two layers of the outer walls
    if (within({box[0], box[1], box[2]}, {box[3], box[4], box[5]}) && std::fabs(dot(way, out)) > 0.7) return true;
  return false;
}

}  // namespace

Building buildingOf(const Room& room, Materials& materials) {
  Soup soup;
  std::vector<Recipe> all;
  for (const auto& item : room.items) {
    if (!item.cut) continue;
    const Drawn drawn = draw(item.name, item.variant, item.sizes);
    std::vector<std::int32_t> slots;
    for (const auto& one : materialsOf(item, drawn.materials, room.parts.prints())) {
      const auto found = std::find_if(all.begin(), all.end(), [&](const Recipe& r) { return r.key == one.key; });
      slots.push_back(static_cast<std::int32_t>(found - all.begin()));
      if (found == all.end()) all.push_back(one);
    }
    addSolids(soup, drawn, item.at, slots, shellOf(item.name));
  }
  each(soup.tri.size(), [&](std::size_t n) { if (soup.shell[n] == Shell::Room && unseen(soup.tri[n], room)) soup.shell[n] = Shell::Unseen; });      // still needed: they give the walls their thickness for the sun
  Building out;
  for (const auto& one : all) out.kinds.push_back(materials.number(one.text));
  out.made = prepare(std::move(soup));
  return out;
}

}  // namespace maker
