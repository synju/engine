#include "lawn.h"

#include <algorithm>
#include <cstring>

namespace maker {
namespace {

/** The flat triangles that lie on the lawn, seen from above: x and y of three corners. Leaves do not count. */
std::vector<double> lying(const Scene& s, const Materials& materials, double tall) {
  std::vector<double> out;
  const auto most = static_cast<float>(tall * 1.2);
  for (std::size_t t = 0; t < s.triangles.size(); t++) {
    if (materials.all[static_cast<std::size_t>(s.kindOf[t])].leaf) continue;
    const auto at = [&](std::size_t c) -> const Row9& { return s.points[static_cast<std::size_t>(s.triangles[t][c])]; };
    const Row9 &a = at(0), &b = at(1), &c = at(2);
    const float middle = (a[2] + b[2] + c[2]) / 3;
    if (!(middle > -0.008f && middle < most)) continue;
    const Flat3 p = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, q = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const Flat3 n = {p[1] * q[2] - p[2] * q[1], p[2] * q[0] - p[0] * q[2], p[0] * q[1] - p[1] * q[0]};
    if (!(std::fabs(n[2]) > 4e-4f && std::fabs(n[2]) > 0.9f * std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]))) continue;
    for (const Row9* one : {&a, &b, &c}) { out.push_back((*one)[0]); out.push_back((*one)[1]); }
  }
  return out;
}

}  // namespace

Lawn lawnOf(const Scene& scene, const Room& room, const Materials& materials) {
  Lawn out;
  if (room.lawn.empty()) return out;
  const auto [x0, y0, x1, y1] = room.plot;
  const int wide_ = static_cast<int>(std::ceil((x1 - x0) / Lawn::WIDE)), high = static_cast<int>(std::ceil((y1 - y0) / Lawn::WIDE)), many = static_cast<int>(whole(Lawn::WIDE / Lawn::SMALL));
  std::vector<double> x, y;
  for (int n = 0; n < wide_ * many; n++) x.push_back(x0 + (n + 0.5) * Lawn::SMALL);
  for (int n = 0; n < high * many; n++) y.push_back(y0 + (n + 0.5) * Lawn::SMALL);
  std::vector<unsigned char> grass(x.size() * y.size()), bare(grass.size());
  for (const auto& [a, b, c, d] : room.lawn) for (std::size_t n = 0; n < y.size(); n++) if (y[n] > b && y[n] < d) for (std::size_t k = 0; k < x.size(); k++) if (x[k] > a && x[k] < c) grass[n * x.size() + k] = 255;
  const auto flat = lying(scene, materials, room.lawnTall);
  mow(flat.data(), static_cast<int>(flat.size() / 6), x.data(), y.data(), static_cast<int>(x.size()), static_cast<int>(y.size()), Lawn::SMALL, bare.data());
  for (std::size_t n = 0; n < grass.size(); n++) if (bare[n]) grass[n] = 0;

  const auto w = static_cast<std::size_t>(wide_), h = static_cast<std::size_t>(high);
  std::vector<std::int32_t> whose(w * h, -1);
  for (std::size_t n = 0; n < scene.points.size(); n++) {
    const Row9& p = scene.points[n];
    if (!(std::fabs(p[2] + 0.012f) < 0.002f && p[5] > 0.9f)) continue;
    const long a = static_cast<long>((p[0] - x0) / Lawn::WIDE), b = static_cast<long>((p[1] - y0) / Lawn::WIDE);
    if (a >= 0 && b >= 0 && a < wide_ && b < high) whose[static_cast<std::size_t>(b) * w + static_cast<std::size_t>(a)] = scene.lightOf[n];
  }
  const auto some = [&](bool with) { return std::any_of(whose.begin(), whose.end(), [&](std::int32_t n) { return (n >= 0) == with; }); };
  while (some(false) && some(true)) for (const auto& [down, right] : {std::pair<std::size_t, std::size_t>{1, 0}, {h - 1, 0}, {0, 1}, {0, w - 1}}) {      // empty ones take that of a neighbour
    const auto before = whose;
    for (std::size_t b = 0; b < h; b++) for (std::size_t a = 0; a < w; a++) if (before[b * w + a] < 0) whose[b * w + a] = before[(b + h - down) % h * w + (a + w - right) % w];
  }
  out.wide = wide_; out.high = high;
  out.bytes.resize(4 * whose.size() + grass.size());
  for (std::size_t n = 0; n < whose.size(); n++) { const auto site = static_cast<float>(std::max(whose[n], 0)); std::memcpy(&out.bytes[4 * n], &site, 4); }
  std::memcpy(&out.bytes[4 * whose.size()], grass.data(), grass.size());
  return out;
}

}  // namespace maker
