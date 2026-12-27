#include "panes.h"

#include <algorithm>

namespace maker {
namespace {

constexpr double LEAST = 0.012;                   // square metres: smaller surfaces are left as they are
constexpr double FLOOR = 0.0125, UP = 0.007, SIDE = 0.012, WALL = 0.022, CEILING = 0.05;       // metres: the side of a dot on each kind of surface

/** For every pair of an old number and a chart the number it gets: the old one if it is the only one that has it, else a new one from many on. */
struct Split { std::vector<std::int32_t> number, again, pairs, charts; };       // of each row; the old ones there are once more; of each pair: its number, its chart
Split split(const std::vector<std::uint64_t>& old, const std::vector<std::int32_t>& chart, std::size_t charts, const std::vector<char>& taken, std::size_t many) {
  std::vector<Keyed> keys(old.size());
  each(old.size(), [&](std::size_t n) { keys[n] = {old[n] * (charts + 1) + static_cast<std::uint64_t>(chart[n]), static_cast<std::uint32_t>(n)}; });
  sortKeyed(keys);
  Split out;
  out.number.resize(old.size());
  std::uint64_t before = ~0ULL;
  for (std::size_t n = 0; n < keys.size(); n++) {
    if (!n || keys[n].key != keys[n - 1].key) {
      const std::uint64_t who = keys[n].key / (charts + 1);
      out.charts.push_back(static_cast<std::int32_t>(keys[n].key % (charts + 1)));
      if (!taken[who] && who != before) out.pairs.push_back(static_cast<std::int32_t>(who));
      else { out.pairs.push_back(static_cast<std::int32_t>(many + out.again.size())); out.again.push_back(static_cast<std::int32_t>(who)); }
      before = who;
    }
    out.number[keys[n].at] = out.pairs.back();
  }
  return out;
}

}  // namespace

Charts::Charts(const Scene& scene, const Things& things, const std::vector<char>& fit) {
  struct Flat { Triple way; double size; std::array<std::int32_t, 5> name; };             // name: the thing, which way, how far along it
  std::vector<Flat> flat;
  const auto end = [&](std::uint32_t t, std::size_t c) -> const Row9& { return scene.points[static_cast<std::size_t>(scene.triangles[t][c])]; };
  for (std::uint32_t t = 0; t < fit.size(); t++) {
    if (!fit[t]) continue;
    const Triple a = wide(end(t, 0).data()), b = wide(end(t, 1).data()), c = wide(end(t, 2).data());
    Triple way = cross(b - a, c - a);
    const double size = norm(way), over = std::max(size, 1e-15);
    way = {way[0] / over, way[1] / over, way[2] / over};
    Triple all{};
    for (std::size_t k = 0; k < 3; k++) all[k] = end(t, 0)[3 + k] + end(t, 1)[3 + k] + end(t, 2)[3 + k];
    if (dot(way, all) < 0) way = {-way[0], -way[1], -way[2]};
    if (!(size > 1e-10) || !(std::min({dot(wide(end(t, 0).data() + 3), way), dot(wide(end(t, 1).data() + 3), way), dot(wide(end(t, 2).data() + 3), way)}) > 0.7)) continue;
    const double off = (dot(a, way) + dot(b, way) + dot(c, way)) / 3;
    const auto step = [](double x) { return static_cast<std::int32_t>(whole(x)); };
    rows.push_back(t);
    flat.push_back({way, size / 2, {scene.whose[t], step(way[0] * 50), step(way[1] * 50), step(way[2] * 50), step(off * 500)}});
  }
  const auto order = ordered(rows.size(), [&](std::uint32_t a, std::uint32_t b) { return flat[a].name < flat[b].name; });
  on.assign(rows.size(), -1);
  for (std::size_t from = 0, next; from < order.size(); from = next) {
    double area = 0;
    for (next = from; next < order.size() && flat[order[next]].name == flat[order[from]].name; next++) area += flat[order[next]].size;
    if (!(area > LEAST)) continue;
    Triple normal{};
    for (std::size_t n = from; n < next; n++) normal = normal + flat[order[n]].way * flat[order[n]].size;
    const double far = norm(normal);
    normal = {normal[0] / far, normal[1] / far, normal[2] / far};
    const auto thing = static_cast<std::size_t>(flat[order[from]].name[0]);
    const Place& turn = things.all[thing].at;
    Triple a{};
    double least_ = 1e300;
    for (std::size_t k = 0; k < 3; k++) {
      Triple axis = {turn[k], turn[4 + k], turn[8 + k]};
      const double long_ = norm(axis);
      axis = {axis[0] / long_, axis[1] / long_, axis[2] / long_};
      if (const double lean = std::fabs(dot(normal, axis)); lean < least_) { least_ = lean; a = axis; }
    }
    a = a - normal * dot(a, normal);
    const double long_ = norm(a);
    a = {a[0] / long_, a[1] / long_, a[2] / long_};
    const Triple b = cross(normal, a);
    double u0 = 1e300, u1 = -1e300, v0 = 1e300, v1 = -1e300;
    std::vector<double> w;
    for (std::size_t n = from; n < next; n++) for (std::size_t c = 0; c < 3; c++) {
      const Triple p = wide(end(rows[order[n]], c).data());
      const double u = dot(p, a), v = dot(p, b);
      u0 = std::min(u0, u); u1 = std::max(u1, u); v0 = std::min(v0, v); v1 = std::max(v1, v);
      w.push_back(dot(p, normal));
    }
    const double across = u1 - u0, along = v1 - v0, up = normal[2], out = pairwise(w) / static_cast<double>(w.size());
    if (std::min(across, along) < 0.02 || (thing && across * along > 12 * area)) continue;
    const double dot_ = thing ? (up > 0.7 ? UP : SIDE) : up > 0.7 ? FLOOR : up < -0.7 ? CEILING : WALL;
    const auto dots = [&](double side) { return std::trunc(std::clamp(std::ceil(side / dot_) + 1, 4.0, WIDE - 2.0)); };
    const Triple corner = a * u0 + b * v0 + normal * out, right = a * across, tall = b * along;
    for (std::size_t n = from; n < next; n++) on[order[n]] = static_cast<std::int32_t>(box.size());
    box.push_back({corner[0], corner[1], corner[2], right[0], right[1], right[2], tall[0], tall[1], tall[2], normal[0], normal[1], normal[2], 0, 0, dots(across), dots(along)});
  }
  // Next to one another in rows, the highest first.
  double x = 1, y = 1, tallest = 0;
  for (const auto k : ordered(box.size(), [&](std::uint32_t a, std::uint32_t b) { return box[a][15] > box[b][15]; })) {
    if (x + box[k][14] > WIDE) { x = 1; y += tallest; tallest = 0; }
    box[k][12] = x; box[k][13] = y;
    x += box[k][14]; tallest = std::max(tallest, box[k][15]);
  }
  high = static_cast<int>(y + tallest);
  std::size_t kept = 0;
  for (std::size_t n = 0; n < rows.size(); n++) if (on[n] >= 0) { rows[kept] = rows[n]; on[kept++] = on[n]; }
  rows.resize(kept); on.resize(kept);
}

void Charts::apart(Scene& s) const {
  const std::size_t points = s.points.size();
  std::vector<char> flat(s.triangles.size()), taken(points);
  for (const auto t : rows) flat[t] = 1;
  for (std::size_t t = 0; t < flat.size(); t++) if (!flat[t]) for (const auto p : s.triangles[t]) taken[static_cast<std::size_t>(p)] = 1;
  std::vector<std::uint64_t> old(3 * rows.size());
  std::vector<std::int32_t> chart(old.size());
  for (std::size_t n = 0; n < old.size(); n++) { old[n] = static_cast<std::uint64_t>(s.triangles[rows[n / 3]][n % 3]); chart[n] = on[n / 3]; }
  const Split now = split(old, chart, box.size(), taken, points);
  for (std::size_t n = 0; n < old.size(); n++) s.triangles[rows[n / 3]][n % 3] = now.number[n];
  s.points.reserve(points + now.again.size()); s.lightOf.reserve(points + now.again.size()); s.sortOf.reserve(points + now.again.size());
  for (const auto p : now.again) {
    const auto k = static_cast<std::size_t>(p);
    s.points.push_back(Row9(s.points[k])); s.lightOf.push_back(std::int32_t{s.lightOf[k]}); s.sortOf.push_back(Sort{s.sortOf[k]});
  }
  s.chart.assign(s.points.size(), -1);
  for (std::size_t n = 0; n < now.pairs.size(); n++) s.chart[static_cast<std::size_t>(now.pairs[n])] = now.charts[n];

  std::vector<char> others(s.probe.size());       // the spots of light something round needs
  std::vector<std::uint32_t> mine;
  old.clear(); chart.clear();
  for (std::uint32_t p = 0; p < s.points.size(); p++) {
    if (s.chart[p] < 0) { others[static_cast<std::size_t>(s.lightOf[p])] = 1; continue; }
    mine.push_back(p); old.push_back(static_cast<std::uint64_t>(s.lightOf[p])); chart.push_back(s.chart[p]);
  }
  const Split light = split(old, chart, box.size(), others, others.size());
  for (std::size_t n = 0; n < mine.size(); n++) s.lightOf[mine[n]] = light.number[n];
  for (const auto p : light.again) {
    const auto k = static_cast<std::size_t>(p);
    s.probe.push_back(Row7(s.probe[k])); s.probeKind.push_back(std::int32_t{s.probeKind[k]}); s.probeSort.push_back(Sort{s.probeSort[k]});
  }
}

std::array<float, 2> Charts::place(const float* spot, std::int32_t chart) const {
  const Row& b = box[static_cast<std::size_t>(chart)];
  const Triple off = wide(spot) - Triple{b[0], b[1], b[2]};
  std::array<float, 2> out{};
  for (std::size_t n = 0; n < 2; n++) {
    const Triple side = {b[3 + 3 * n], b[4 + 3 * n], b[5 + 3 * n]};
    out[n] = static_cast<float>((b[12 + n] + 0.5 + std::clamp(dot(off, side) / dot(side, side), 0.0, 1.0) * (b[14 + n] - 1)) / (n ? high : WIDE));
  }
  return out;
}

}  // namespace maker
