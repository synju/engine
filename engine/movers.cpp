#include "engine/movers.h"

#include <algorithm>
#include <tuple>

namespace engine {

std::size_t Movers::shape(Window& window, const StoredRoom& about, const StoredRoom::Chunk& chunk) {
  about_ = &about;
  Shape made{window.mesh(chunk.corners, chunk.triangles), chunk.parts, chunk.solid, 0};
  for (const Corner& one : chunk.corners) made.size = std::max(made.size, length({one.x, one.y, one.z}));
  for (const StoredRoom::Part& part : chunk.parts) if (part.material >= 0 && std::find(used.begin(), used.end(), part.material) == used.end()) used.push_back(part.material);
  kept.push_back(std::move(made));
  return kept.size() - 1;
}

Box Movers::around(const One& one) const { const float r = kept[one.shape].size; return {one.at - Vec3{r, r, r}, one.at + Vec3{r, r, r}}; }

Movers::Body Movers::body(const One& one) {
  const Turn& r = one.turn;
  Body told{{{r[0], r[3], r[6], 0, r[1], r[4], r[7], 0, r[2], r[5], r[8], 0, one.at.x, one.at.y, one.at.z, 1}}, {}, one.place.outside, static_cast<float>(one.place.one), static_cast<float>(one.place.other), one.place.part};
  for (std::size_t k = 0; k < 6; k++) told.six[k] = {one.light[k].x, one.light[k].y, one.light[k].z, 0};
  return told;
}

void Movers::shapes(Picture& picture, const Mat4& view, bool forBeams) const {
  for (const One& one : all) {
    const Shape& its = kept[one.shape];
    if (!one.shown || !its.solid || (forBeams && !one.beams) || !within(around(one), view)) continue;
    const Mat4 where = body(one).body;
    picture.forCorners(1, &where, sizeof where);
    picture.use(its.mesh);
    picture.draw(0, its.solid);
  }
}

void Movers::surfaces(Picture& picture, const Room& room, const Mat4& view, bool glass, const std::function<void(Surface)>& begin) const {
  struct Line { const One* one; const StoredRoom::Part* part; Surface surface; };
  std::vector<Line> lines;
  for (const One& one : all) {
    if (!one.shown || (glass && !one.clear) || !within(around(one), view)) continue;
    for (const StoredRoom::Part& part : kept[one.shape].parts) {
      const Surface surface = surfaceOf(part.material);
      if ((surface == Surface::Glass) == glass) lines.push_back({&one, &part, surface});
    }
  }
  std::stable_sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return std::tuple(a.surface, a.part->material, a.part->dye) < std::tuple(b.surface, b.part->material, b.part->dye); });
  int last = 0, lastDye = -2;
  const auto draw = [&](Surface now, const Line& line) {
    static_cast<void>(now);
    const Body told = body(*line.one);
    picture.forCorners(1, &told, sizeof told);
    const int material = line.part->material, dye = line.part->dye;
    if (material != last || dye != lastDye) {
      last = material; lastDye = dye;
      const Own* mine = material < 0 ? &own[static_cast<std::size_t>(-1 - material)] : nullptr;
      if (mine) {
        const std::array reads{Read{mine->pictures[0], Reads::Once}, Read{mine->pictures[1], Reads::Once}, Read{mine->pictures[2], Reads::Once}, Read{mine->pictures[0], Reads::Once}};
        picture.colourTextures(6, reads);
        picture.forColours(2, &mine->paint, sizeof mine->paint);
      } else room.material(picture, material);
      if (dye >= 0 && dyes[static_cast<std::size_t>(dye)]) {
        Paint paint = mine ? mine->paint : about_->materials[static_cast<std::size_t>(material)].paint;
        paint.under = *dyes[static_cast<std::size_t>(dye)]; paint.dyed = surfaceOf(material) == Surface::Art && line.part->printed ? 2.0f : 1.0f;
        picture.forColours(2, &paint, sizeof paint);
      }
    }
    picture.use(kept[line.one->shape].mesh);
    picture.draw(line.part->from, line.part->corners);
  };
  if (glass) {
    for (const Surface now : {Surface::Through, Surface::Glass}) if (!lines.empty()) { begin(now); lastDye = -2; for (const Line& line : lines) draw(now, line); }
    return;
  }
  Surface now = Surface::Count;
  for (const Line& line : lines) { if (line.surface != now) { begin(now = line.surface); lastDye = -2; } draw(now, line); }
}

}  // namespace engine
