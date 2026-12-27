#include "cut.h"

#include <algorithm>

#include "sums.h"

namespace maker {
namespace {

/** A value as it counts when two are compared: 1, 1.0 and True are the same, and the order of names does not matter. */
Value plainly(const Value& from) {
  if (from.numeric()) return from.number();
  if (const auto* many = from.list()) { Value::List out; for (const auto& one : *many) out.push_back(plainly(one)); return out; }
  if (const auto* all = from.dict()) {
    Value::Dict out;
    for (const auto& [name, one] : *all) out.emplace_back(name, plainly(one));
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    return out;
  }
  return from;
}

}  // namespace

Recipe recipeOf(const Value& made) { return {made.json(), plainly(made).json()}; }
Recipe recipeOf(const std::string& text) { return recipeOf(readJson(text)); }

Recipe wallSurface(int kind) {
  switch (kind) {
    case 0: return scan({"factory_brick"}, {{"family", "wall"}, {"size", 1.2}});
    case 1: return scan({"painted_plaster_wall"}, {{"family", "wall"}, {"size", 2.0}, {"value", 1.15}});
    case 2: return scan({"concrete_wall_008"}, {{"family", "wall"}, {"size", 2.7}, {"saturation", 0.35}});
    default: return scan({"painted_brick"}, {{"family", "wall"}, {"size", 1.8}, {"saturation", 0.06}, {"value", 1.05}});
  }
}

int Cut::slotOf(const Recipe& material) {
  auto& all = made.materials;
  const auto found = std::find_if(all.begin(), all.end(), [&](const Recipe& one) { return one.key == material.key; });
  if (found != all.end()) return static_cast<int>(found - all.begin());
  all.push_back(material);
  return static_cast<int>(all.size()) - 1;
}

void Cut::box(const Triple& size, const Triple& at, const Recipe& material, double bevel, const More& more) {
  Piece p;
  p.form = Form::Slab; p.size = size; p.at = at; p.turn = more.turn; p.flow = more.flow; p.along = more.along;
  p.bevel = std::min(bevel, std::min({size[0], size[1], size[2]}) * 0.45);
  p.slot = slotOf(material);
  if (!p.flow) for (double& x : p.shift) x = dice.uniform(0, 3);
  made.pieces.push_back(p);
}

void Cut::rod(double radius, double length, const Triple& at, const Recipe& material, const Round& how) {
  Piece p;
  p.form = Form::Rod; p.size = {2 * radius, 2 * radius, length}; p.at = at; p.sides = how.sides;
  p.top = how.top.value_or(radius);
  p.bevel = std::min({how.bevel, radius * 0.4, p.top * 0.4, length * 0.4});
  p.upright = how.axis == 'z' && !how.turn;
  p.turn = how.turn ? *how.turn : how.axis == 'x' ? Triple{0, 90, 0} : how.axis == 'y' ? Triple{90, 0, 0} : Triple{};
  p.slot = slotOf(material);
  made.pieces.push_back(p);
}

void Cut::wedge(const Triple& size, const Triple& at, const Recipe& material, bool down) {
  Piece p;
  p.form = down ? Form::Falling : Form::Wedge; p.size = size; p.at = at; p.flow = true;
  p.slot = slotOf(material);
  made.pieces.push_back(p);
}

void Cut::panel(double width, double height, double thick, const Recipe& material, const std::vector<Box>& holes, const Triple& at) {
  const auto [x0, y0, z0] = at;
  std::vector<double> xs = {-width / 2, width / 2}, zs = {0.0, height};
  for (const auto& h : holes) xs.push_back(h[0]);
  for (const auto& h : holes) xs.push_back(h[0] + h[2]);
  for (const auto& h : holes) for (const double z : {h[1], h[1] + h[3]}) if (0 < z && z < height) zs.push_back(z);
  xs = sortedSet(xs); zs = sortedSet(zs);
  const More flow{{}, true, -1};
  for (std::size_t n = 0; n + 1 < xs.size(); n++) {
    const double left = xs[n], right = xs[n + 1], x = (left + right) / 2;
    if (few_) {
      std::vector<Spot> blocked;
      for (const auto& h : holes) if (h[0] < x && x < h[0] + h[2]) blocked.push_back({h[1], h[1] + h[3]});
      blocked = sorted(blocked);
      blocked.push_back({height, height});
      double low = 0;
      for (const auto& [a, b] : blocked) {
        if (a - low > 1e-6) box({right - left, thick, a - low}, {x0 + x, y0, z0 + low}, material, 0, flow);
        low = b;
      }
      continue;
    }
    for (std::size_t k = 0; k + 1 < zs.size(); k++) {
      const double low = zs[k], high = zs[k + 1], z = (low + high) / 2;
      const bool open = std::any_of(holes.begin(), holes.end(), [&](const Box& h) { return h[0] < x && x < h[0] + h[2] && h[1] < z && z < h[1] + h[3]; });
      if (std::min(right - left, high - low) > 1e-6 && !open) box({right - left, thick, high - low}, {x0 + x, y0, z0 + low}, material, 0, flow);
    }
  }
}

double Sizes::number(const char* name, double other) const { const Value* v = get(name); return v ? v->number() : other; }
bool Sizes::yes(const char* name, bool other) const { const Value* v = get(name); return v ? v->yes() : other; }
std::string Sizes::text(const char* name, const char* other) const { const Value* v = get(name); return v ? *v->text() : std::string(other); }

Drawn draw(const std::string& name, int variant, const Value::Dict& sizes, bool few) {
  using Does = void (*)(Cut&, int, const Sizes&);
  static const std::vector<std::pair<const char*, Does>> all = {
    {"Walls", cutWalls}, {"Floor", cutFloor}, {"Ceiling", cutCeiling}, {"Opening", cutOpening}, {"Post", cutPost}, {"Outer wall", cutOuterWall}, {"Ground", cutGround},
    {"Kerb", cutKerb}, {"Yard wall", cutYardWall}, {"Skylight", cutSkylight}, {"Roof", cutRoof}, {"Gutter", cutGutter}, {"Chimney", cutChimney}, {"Shutters", cutShutters},
    {"Shed", cutShed}, {"Garage", cutGarage}, {"Wires", cutWires}, {"Awning", cutAwning}};
  const auto found = std::find_if(all.begin(), all.end(), [&](const auto& one) { return name == one.first; });
  if (found == all.end()) throw std::runtime_error("nobody knows how to cut to size: " + name);
  Cut m(name + std::to_string(variant), few);
  found->second(m, variant, Sizes(sizes));
  return std::move(m.made);
}

}  // namespace maker
