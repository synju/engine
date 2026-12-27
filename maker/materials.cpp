#include "materials.h"

#include <algorithm>
#include <stdexcept>
#include <string_view>

namespace maker {
namespace {

/** What the plain values of each kind are called, in their order. */
const std::vector<const char*>& namesOf(const std::string& kind) {
  static const std::map<std::string, std::vector<const char*>> all = {
    {"scan", {"texture", "size", "tint", "saturation", "value", "bump", "metal", "rough", "turn", "family"}}, {"plain", {"name", "colour", "rough", "metal", "bump", "grain", "glow", "coat"}},
    {"paint", {"name", "colour", "rough", "wear", "under", "under_metal"}}, {"glass", {"name", "tint", "rough", "dirt"}}, {"art", {"name", "svg", "width", "rough", "glow", "coat"}},
    {"cardboard", {"shade"}}, {"leaf", {"name", "colour", "other", "rough", "through"}}};
  const auto found = all.find(kind);
  if (found == all.end()) throw std::runtime_error("no such kind of material: " + kind);
  return found->second;
}

/** Which way the grain of a wood runs in its picture: 1 across, 2 up, 0 for what has none. Close by the shader draws fibres that way. */
int fibres(const std::string& texture) {
  constexpr std::array<std::string_view, 10> ACROSS = {"blue_painted_planks", "dark_wood", "green_rough_planks", "old_wood_floor", "plywood", "wood_floor_worn", "wood_peeling_paint_weathered", "wood_planks", "wood_table_worn", "yard_birch"};
  constexpr std::array<std::string_view, 10> UP = {"brown_planks_03", "fine_grained_wood", "kitchen_wood", "rosewood_veneer1", "rough_wood", "synthetic_wood", "weathered_planks", "wood_table_001", "yard_bark", "bark_brown_02"};
  return std::find(ACROSS.begin(), ACROSS.end(), texture) != ACROSS.end() ? 1 : std::find(UP.begin(), UP.end(), texture) != UP.end() ? 2 : 0;
}
std::string textOf(const Material& one, const char* name) { const Value* v = one.word(name); return v && v->text() ? *v->text() : std::string(); }

Material described(Value::Dict words) {
  Material one;
  one.words = std::move(words);
  const std::string kind = textOf(one, "kind"), name = textOf(one, "name");
  one.scan = kind == "scan"; one.glass = kind == "glass"; one.leaf = kind == "leaf"; one.art = kind == "art";
  one.petal = one.leaf && name.rfind("leaf", 0) != 0;
  const Value* glow = one.word("glow");
  one.glows = glow && glow->yes();
  return one;
}

}  // namespace

Triple Material::three(const char* name, const Triple& other) const {
  const Value* v = word(name);
  return v && v->yes() ? Triple{v->list()->at(0).number(), v->list()->at(1).number(), v->list()->at(2).number()} : other;
}

std::string fileOf(const std::string& picture) {
  std::string out;
  for (const char c : picture) {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
    else if (out.empty() || out.back() != '_') out += '_';
  }
  return out + ".png";
}

std::int32_t Materials::add(Value::Dict words) {
  all.push_back(described(std::move(words)));
  return static_cast<std::int32_t>(all.size()) - 1;
}

std::int32_t Materials::number(const std::string& recipe, const std::string& lamp) {
  const Value made = readJson(recipe);
  const std::string key = made.json() + '\n' + lamp;
  if (const auto found = numbers.find(key); found != numbers.end()) return found->second;
  const std::string& kind = *made.list()->at(0).text();
  const auto& what = *made.list()->at(1).list();
  const auto& names = namesOf(kind);
  Value::Dict words;
  for (std::size_t n = 0; n < std::min(names.size(), what.size()); n++) words.emplace_back(names[n], what[n]);
  for (const auto& [name, one] : *made.list()->at(2).dict()) set(words, name, one);
  set(words, "kind", kind);
  if (kind == "scan") if (const int way = fibres(*find(words, "texture")->text())) set(words, "grain", way);
  std::erase_if(words, [](const auto& one) { return one.first == "svg" || one.first == "width"; });
  if (kind == "art") {
    const std::string& name = *find(words, "name")->text();
    set(words, "picture", fileOf(name));
    if (std::find(art.begin(), art.end(), name) == art.end()) art.push_back(name);
  }
  const auto at = add(std::move(words));
  if (Material& one = all.back(); !lamp.empty() && one.glows) set(one.words, "lamp", lamp);
  numbers.emplace(key, at);
  return at;
}

Triple colourOf(const Material& one, const Fine& fine) {
  if (one.glass) return {0.04, 0.04, 0.04};
  const std::string kind = textOf(one, "kind");
  Triple colour = one.three("colour", {0.3, 0.3, 0.3});
  if (one.leaf) { const Triple other = one.three("other", {}); for (std::size_t n = 0; n < 3; n++) colour[n] = (colour[n] + other[n]) / 2; }
  if (kind == "paint") for (double& c : colour) c *= 0.92;                 // it is a little uneven
  else if (kind == "cardboard") { const double shade = one.number("shade", 1); colour = {0.36 * shade, 0.23 * shade, 0.12 * shade}; }
  const auto small = one.scan ? fine.picture(textOf(one, "texture")) : one.art ? fine.picture(textOf(one, "name")) : std::span<const unsigned char>{};
  if (!small.empty()) {
    static const std::array<double, 256> BRIGHT = [] { std::array<double, 256> t{}; for (std::size_t n = 0; n < 256; n++) t[n] = std::pow(static_cast<double>(n) / 255.0, 2.2); return t; }();
    colour = {};
    for (std::size_t n = 0; n < small.size(); n++) colour[n % 3] += BRIGHT[small[n]];
    for (double& c : colour) c /= static_cast<double>(small.size() / 3);
    if (one.scan) {
      const double high = std::max({colour[0], colour[1], colour[2]}), much = one.number("saturation", 1), value = one.number("value", 1);
      const Triple tint = one.three("tint", {1, 1, 1});
      for (std::size_t n = 0; n < 3; n++) colour[n] = (high - (high - colour[n]) * much) * value * tint[n];
    }
  }
  for (double& c : colour) c = std::clamp(c, 0.0, 0.92);
  return colour;
}

}  // namespace maker
