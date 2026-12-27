// Walls, floors, ceilings and what lines the openings between rooms. As room.py and more_room.py draw them.
#include <algorithm>

#include "cut.h"
#include "layouts.h"

namespace maker {
namespace {

using Holes = std::vector<Box>;                   // left, bottom, width, height
constexpr int LONGEST = -1;

/** The parts of the holes between two heights, measured from the lower one. */
Holes clip(const Holes& holes, double low, double high) {
  Holes out;
  for (const auto& [x, z, w, h] : holes) if (z < high && z + h > low) out.push_back({x, std::max(z, low) - low, w, std::min(z + h, high) - std::max(z, low)});
  return out;
}
/** A strip of wall covering, standing out from the wall. */
void band(Cut& m, double low, double high, double out, const Recipe& material, double width, const Holes& holes, double y = 0.0) {
  m.panel(width, high - low, out, material, clip(holes, low, high), {0, y - out / 2, low});
}
/** A post up the wall, broken where a door or window is in the way. */
void upright(Cut& m, double x, double wide, double out, const Recipe& material, double height, const Holes& holes, double y = 0.0) {
  std::vector<Spot> past;
  for (const auto& [hx, z, w, h] : holes) if (hx < x + wide / 2 && hx + w > x - wide / 2) past.push_back({z, z + h});
  past = sorted(past);
  past.push_back({height, height});
  double low = 0.0;
  for (const auto& [z0, z1] : past) {
    if (z0 - low > 0.02) m.box({wide, out, z0 - low}, {x, y - out / 2, low}, material, 0.003);
    low = std::max(low, z1);
  }
}
/** A flat box, cut away where there is a gap: there is no building there. */
void lay(Cut& m, const Triple& size, const Triple& at, const Recipe& material, double bevel, const std::vector<Box>& gaps, const Cut::More& more = {}) {
  if (gaps.empty()) return m.box(size, at, material, bevel, more);
  const auto [w, d, tall] = size;
  const auto [x, y, z] = at;
  if (more.turn != Triple{}) {                    // a narrow strip on its side: cut across, not along
    for (const auto& [a, _, b, end] : around({x - w / 2, y - 0.001, x + w / 2, y + 0.001}, gaps)) m.box({b - a, d, tall}, {(a + b) / 2, y, z}, material, bevel, more);
    return;
  }
  for (const auto& [a, b, c, e] : around({x - w / 2, y - d / 2, x + w / 2, y + d / 2}, gaps)) m.box({c - a, e - b, tall}, {(a + c) / 2, (b + e) / 2, z}, material, bevel, more);
}

const Cut::More FLOW{{}, true, LONGEST};
Recipe tileTrim() { return plain({"tile trim", Triple{0.02, 0.1, 0.12}, 0.2}, {{"coat", 0.5}}); }

void plainFloor(Cut& m, int v, double width, double depth, const std::vector<Box>& gaps) {
  const Recipe surface = v == 0 ? scan({"concrete_floor_worn_001", 3.0}, {{"family", "floor"}}) : v == 1 ? scan({"old_wood_floor", 3.0}, {{"value", 1.3}, {"family", "floor"}})
    : v == 2 ? scan({"concrete_floor_painted", 2.0}, {{"value", 1.1}, {"saturation", 0.55}, {"family", "floor"}}) : scan({"rubber_tiles", 2.0}, {{"value", 1.4}, {"family", "floor"}});
  lay(m, {width, depth, 0.05}, {0, 0, -0.05}, surface, 0, gaps, FLOW);
}

Recipe trimOf(int v) {
  return v == 0 ? woodPaint("trim white", {0.62, 0.6, 0.54}, 0.45, 0.35) : v == 1 ? oldWood() : v == 2 ? darkSteel() : pine();
}

}  // namespace

void cutWalls(Cut& m, int all, const Sizes& s) {
  const double width = s.number("width", 3.0), height = s.number("height", 2.8);
  const auto holes = s.rows<4>("holes");
  if (all < 4) return m.panel(width, height, 0.12, wallSurface(all), holes, {0, 0.06, 0});
  const int v = all - 4;
  constexpr std::array<int, 8> BASE = {1, 1, 0, 2, 2, 3, 1, 1};
  const Recipe tiles = scan({"long_white_tiles", 1.3}, {{"family", "tiles"}});
  m.panel(width, height, 0.12, v == 6 ? tiles : wallSurface(BASE[static_cast<std::size_t>(v)]), holes, {0, 0.06, 0});
  if (v == 0) {                                   // boarded up to the waist
    const Recipe board = woodPaint("wainscot", {0.13, 0.2, 0.12}, 0.45, 0.4);
    band(m, 0.1, 1.0, 0.012, board, width, holes);
    for (int k = 0; k < static_cast<int>(width / 0.1); k++) upright(m, -width / 2 + 0.05 + k * 0.1, 0.09, 0.016, board, 1.0, holes);
    band(m, 1.0, 1.05, 0.035, board, width, holes);
    band(m, 0.0, 0.12, 0.026, board, width, holes);
  } else if (v == 1) {                            // tiled to shoulder height
    band(m, 0.0, 1.5, 0.01, scan({"long_white_tiles", 1.3}, {{"family", "wall"}}), width, holes);
    band(m, 1.5, 1.54, 0.016, tileTrim(), width, holes);
  } else if (v == 2) {                            // brick piers and a ledge
    for (const double x : {-width / 2 + 0.17, 0.0, width / 2 - 0.17})
      if (std::none_of(holes.begin(), holes.end(), [&](const Box& h) { return h[0] < x + 0.17 && h[0] + h[2] > x - 0.17; })) m.box({0.34, 0.1, height}, {x, -0.05, 0}, wallSurface(0), 0.004, FLOW);
    band(m, 0.0, 0.22, 0.05, wallSurface(0), width, holes);
  } else if (v == 3) {                            // bare studs and sheet
    band(m, 0.0, height, 0.012, scan({"plywood", 0.9}, {{"value", 1.5}}), width, holes);
    const int many = static_cast<int>(width / 0.45);
    for (int k = 0; k < many + 1; k++) upright(m, -width / 2 + 0.024 + k * (width - 0.048) / many, 0.045, 0.09, pine(), height, holes, -0.012);
    for (const double low : {0.0, height / 2, height - 0.045}) band(m, low, low + 0.045, 0.088, pine(), width, holes, -0.012);
  } else if (v == 4) {                            // two-tone paint with a line
    band(m, 0.0, 1.2, 0.002, scan({"painted_plaster_wall", 2.0}, {{"tint", Triple{0.2, 0.34, 0.33}}, {"value", 1.2}, {"family", "wall"}}), width, holes);
    band(m, 1.2, 1.225, 0.003, plain({"paint line", Triple{0.02, 0.02, 0.022}, 0.5}), width, holes);
    band(m, 0.0, 0.1, 0.018, paint({"skirting", Triple{0.05, 0.052, 0.056}, 0.4, 0.6}), width, holes);
  } else if (v == 6) {                            // tiled all the way up
    band(m, 0.0, 0.08, 0.012, tileTrim(), width, holes);
  } else if (v == 7) {                            // tiled up to the hand basin
    band(m, 0.0, 1.25, 0.01, tiles, width, holes);
    band(m, 1.25, 1.28, 0.015, tileTrim(), width, holes);
  } else {                                        // iron sheet on steel rails
    band(m, 0.0, height, 0.02, scan({"corrugated_iron_02", 2.7}, {{"value", 1.6}, {"metal", 0.6}, {"family", "wall"}}), width, holes);
    const Recipe rail = paint({"girt", Triple{0.23, 0.045, 0.03}, 0.5, 0.9});
    for (const double low : {0.1, 1.0, 1.95, height - 0.12}) band(m, low, low + 0.08, 0.05, rail, width, holes, -0.02);
  }
}

void cutFloor(Cut& m, int all, const Sizes& s) {
  const double width = s.number("width", 3.0), depth = s.number("depth", 3.0);
  const auto gaps = s.rows<4>("gaps");
  if (all < 4) return plainFloor(m, all, width, depth, gaps);
  const int v = all - 4;
  if (v == 0) {                                   // real boards with gaps
    lay(m, {width, depth, 0.03}, {0, 0, -0.055}, plain({"under floor", Triple{0.012, 0.01, 0.009}, 0.95}), 0, gaps);
    const int rows = static_cast<int>(depth / 0.14);
    for (int k = 0; k < rows; k++) {
      const double y = -depth / 2 + (k + 0.5) * depth / rows, joint = m.dice.uniform(-0.35, 0.35) * width;
      for (const auto& [a, b] : {Spot{-width / 2, joint - 0.0015}, Spot{joint + 0.0015, width / 2}}) lay(m, {b - a, depth / rows - 0.003, 0.025}, {(a + b) / 2, y, -0.025}, pine(), 0.0012, gaps, {{}, false, 0});
    }
    return;
  }
  const Recipe base = v == 5 ? scan({"square_tiles_03", 2.0}, {{"value", 1.5}, {"saturation", 0.5}, {"family", "tiles"}}) : v == 1 ? scan({"concrete_floor_worn_001", 3.0}, {{"family", "floor"}})
    : v == 2 ? scan({"dirty_concrete", 3.0}, {{"family", "floor"}}) : v == 3 ? scan({"interior_tiles", 1.9}, {{"family", "floor"}})
    : scan({"metal_plate", 0.5}, {{"saturation", 0.25}, {"value", 1.3}, {"metal", 0.8}, {"family", "floor"}});
  lay(m, {width, depth, 0.05}, {0, 0, -0.05}, base, 0, gaps, FLOW);
  if (v == 1) {                                   // painted walkway
    const Recipe line = paint({"floor line", Triple{0.62, 0.42, 0.02}, 0.5, 1.2}, {{"under", Triple{0.2, 0.2, 0.2}}, {"under_metal", 0}});
    for (const double y : {-0.45, 0.45}) m.box({width, 0.075, 0.0008}, {0, y, 0}, line, 0);
  } else if (v == 2) {                            // cut joints and a drain
    const Recipe dark = darkHole();
    for (int k = 1; k < static_cast<int>(width / 1.5) + 1; k++) m.box({0.008, depth, 0.0006}, {-width / 2 + k * 1.5, 0, 0}, dark, 0);
    for (int k = 1; k < static_cast<int>(depth / 1.5) + 1; k++) m.box({width, 0.008, 0.0006}, {0, -depth / 2 + k * 1.5, 0}, dark, 0);
    m.box({0.24, 0.24, 0.0008}, {0.3, 0.3, 0}, dark, 0);
    for (int k = 0; k < 9; k++) m.box({0.011, 0.24, 0.004}, {0.3 + (k - 4) * 0.028, 0.3, 0}, darkSteel(), 0.0005);
  } else if (v == 4) {                            // plate edges and bolts
    for (int n = 1; n < static_cast<int>(width); n++) {
      const double x = -width / 2 + n * 1.0;
      m.box({0.006, depth, 0.0008}, {x, 0, 0}, darkHole(), 0);
      for (int k = 0; k < static_cast<int>(depth / 0.5); k++) for (const int side : {-1, 1}) m.rod(0.011, 0.004, {x + side * 0.04, -depth / 2 + 0.25 + k * 0.5, 0}, steel(), {.sides = 6});
    }
  }
}

void cutCeiling(Cut& m, int all, const Sizes& s) {
  const double width = s.number("width", 3.0), depth = s.number("depth", 3.0);
  const auto gaps = s.rows<4>("gaps");
  if (all < 3) {
    const Recipe surface = all == 0 ? scan({"painted_plaster_wall", 2.0}, {{"value", 1.3}, {"family", "ceiling"}}) : all == 1 ? scan({"corrugated_iron_02", 2.7}, {{"value", 1.6}, {"metal", 0.6}, {"family", "ceiling"}})
      : scan({"wood_planks", 1.5}, {{"value", 1.2}, {"family", "ceiling"}});
    return lay(m, {width, depth, 0.04}, {0, 0, 0}, surface, 0, gaps, FLOW);
  }
  const int v = all - 3;
  if (v == 0) {                                   // office tiles in a grid
    lay(m, {width, depth, 0.03}, {0, 0, 0.004}, plain({"ceiling tile", Triple{0.62, 0.61, 0.57}, 0.95}, {{"bump", 1.4}, {"grain", 160}}), 0, gaps);
    const Recipe white = whitePlastic();
    for (int k = 0; k < static_cast<int>(width / 0.6) + 1; k++) lay(m, {0.024, depth, 0.008}, {-width / 2 + k * 0.6, 0, -0.002}, white, 0.0005, gaps);
    for (int k = 0; k < static_cast<int>(depth / 0.6) + 1; k++) lay(m, {width, 0.024, 0.0078}, {0, -depth / 2 + k * 0.6, -0.002}, white, 0.0005, gaps);
  } else if (v == 1) {                            // open joists under the boards above
    lay(m, {width, depth, 0.025}, {0, 0, 0.0}, scan({"weathered_planks", 1.6}, {{"value", 1.3}, {"family", "ceiling"}}), 0, gaps, FLOW);
    const int many = static_cast<int>(width / 0.42);
    for (int k = 0; k < many + 1; k++) lay(m, {0.048, depth, 0.17}, {-width / 2 + 0.03 + k * (width - 0.06) / many, 0, -0.17}, pine(), 0.003, gaps);
  } else if (v == 2) {                            // steel deck on purlins
    const Recipe sheet = scan({"corrugated_iron_02", 2.7}, {{"value", 1.6}, {"metal", 0.6}, {"family", "ceiling"}}), purlin = paint({"purlin", Triple{0.27, 0.285, 0.29}, 0.45, 0.7});
    for (int k = 0; k < static_cast<int>(depth / 0.2); k++) {
      const double y = -depth / 2 + 0.1 + k * 0.2;
      lay(m, {width, 0.11, 0.004}, {0, y, 0.0}, sheet, 0.001, gaps);
      lay(m, {width, 0.1, 0.004}, {0, y + 0.1, 0.045}, sheet, 0.001, gaps);
      for (const int side : {-1, 1}) lay(m, {width, 0.047, 0.003}, {0, y + side * 0.053, 0.0225}, sheet, 0, gaps, {{side * 80.0, 0, 0}, false, LONGEST});
    }
    for (const double x : {-width / 2 + 0.3, 0.0, width / 2 - 0.3}) {
      for (const double z : {-0.012, -0.14}) lay(m, {0.07, depth, 0.008}, {x, 0, z}, purlin, 0.001, gaps);
      lay(m, {0.006, depth, 0.12}, {x, 0, -0.132}, purlin, 0, gaps);
    }
  } else {                                        // narrow painted boards
    const Recipe board = woodPaint("ceiling board", {0.62, 0.61, 0.56}, 0.45, 0.4);
    for (int k = 0; k < static_cast<int>(depth / 0.09); k++) lay(m, {width, 0.087, 0.018}, {0, -depth / 2 + 0.045 + k * 0.09, 0}, board, 0.004, gaps);
  }
}

void cutOpening(Cut& m, int v, const Sizes& s) {
  const double width = s.number("width", 0.94), height = s.number("height", 2.08), depth = s.number("depth", 0.3);
  const Recipe trim = trimOf(v);
  for (const int side : {-1, 1}) m.box({0.075, depth, height + 0.072}, {side * (width / 2 + 0.005), 0, 0}, trim, 0.004);
  m.box({width + 0.08, depth, 0.074}, {0, 0, height - 0.003}, trim, 0.004);
  m.box({width - 0.066, 0.24, 0.007}, {0, 0, -0.001}, trimOf(std::array{1, 1, 2, 3}[static_cast<std::size_t>(v)]), 0.002);       // over the joint of the two floors
}

void cutPost(Cut& m, int v, const Sizes& s) {
  const Recipe surface = v < 3 ? trimOf(v) : v == 3 ? scan({"concrete_wall_008", 2.7}, {{"saturation", 0.3}}) : wallSurface(0);
  m.box({s.number("width", 0.3), s.number("depth", 0.3), s.number("height", 2.8)}, {0, 0, 0}, surface, 0.004, {{}, v == 4, LONGEST});
}

}  // namespace maker
