#include "apart.h"

#include <map>
#include <unordered_map>
#include <unordered_set>

namespace maker {
namespace {

constexpr double CLOSE = 0.0003;                  // nearer than this counts as the same plane
constexpr double GAP = 0.0004, SMALL = 0.00015;   // what is put between them, and between little faces
constexpr double LITTLE = 0.00015;                // square metres
constexpr double MOST = 0.002;                    // never move a face further than this
constexpr double LEVEL = 0.00001;                 // further apart than this, one is on top
constexpr double TOUCH = 0.0003;                  // sharing less than this is only touching
constexpr double SPECK = 5e-7;                    // smaller faces do not matter

/** Two axes in the plane that looks that way. */
std::array<Triple, 2> plane(const Triple& n) {
  Triple side = cross(n, std::fabs(n[2]) < 0.9 ? Triple{0, 0, 1} : Triple{1, 0, 0});
  side = side * (1 / norm(side));
  return {side, cross(n, side)};
}
struct Extent { Spot low{1e300, 1e300}, high{-1e300, -1e300}; };
Extent extentOf(const std::vector<Corners>& place, const Flats& f, std::uint32_t face, const std::array<Triple, 2>& axes) {
  Extent e;
  for (std::uint32_t n = f.first[face]; n < f.first[face + 1]; n++) for (const Triple& p : place[f.rows[f.order[n]]]) for (std::size_t k = 0; k < 2; k++) {
    const double x = dot(p, axes[k]);
    e.low[k] = std::min(e.low[k], x); e.high[k] = std::max(e.high[k], x);
  }
  return e;
}
bool overlap(const Extent& a, const Extent& b) {
  for (std::size_t k = 0; k < 2; k++) if (!(std::min(a.high[k], b.high[k]) - std::max(a.low[k], b.low[k]) > TOUCH)) return false;
  return true;
}

/** Faces such as the rounded strip along an edge, that lean against a larger face. They share its points, so they go along with it by themselves. */
std::vector<char> trims(const std::vector<Tri>& corners, const Flats& f, std::size_t points) {
  constexpr std::uint32_t NONE = ~0U;
  std::vector<std::uint32_t> largest(points, NONE);
  for (std::size_t n = 0; n < f.rows.size(); n++) for (const auto p : corners[f.rows[n]]) {
    auto& best = largest[static_cast<std::size_t>(p)];
    if (best == NONE || f.size[f.face[n]] > f.size[best] || (f.size[f.face[n]] == f.size[best])) best = f.face[n];
  }
  std::vector<char> out(f.many());
  for (std::size_t n = 0; n < f.rows.size(); n++) for (const auto p : corners[f.rows[n]]) {
    const auto main = largest[static_cast<std::size_t>(p)], face = f.face[n];
    if (main != face && std::fabs(dot(f.way[main], f.way[face])) > 0.1) out[face] = 1;
  }
  return out;
}

struct Clash { std::uint32_t a, b; double above; };       // how far b lies above a
/** Pairs of flat faces of different parts in one plane, looking the same way, overlapping. */
std::vector<Clash> clashes(const std::vector<Corners>& place, const std::vector<Tri>& corners, const std::vector<std::uint32_t>& part, const Flats& f, std::size_t points) {
  const auto trim = trims(corners, f, points);
  std::vector<std::uint32_t> owner(f.many());
  for (std::size_t n = 0; n < f.rows.size(); n++) owner[f.face[n]] = part[f.rows[n]];
  std::vector<Clash> out;
  std::unordered_map<std::uint64_t, std::size_t> known;
  for (const double shift : {0.0, 0.5}) {         // twice, for those on the border between two groups
    std::map<std::array<long, 3>, std::size_t> number;
    std::vector<std::vector<std::uint32_t>> look;
    for (std::uint32_t n = 0; n < f.many(); n++) {
      if (!(f.size[n] > SPECK) || trim[n]) continue;
      std::array<long, 3> key{};
      for (std::size_t k = 0; k < 3; k++) key[k] = std::lrint(f.way[n][k] * 100 + shift);
      const auto [at, fresh] = number.try_emplace(key, look.size());
      if (fresh) look.emplace_back();
      look[at->second].push_back(n);
    }
    std::vector<std::vector<Clash>> found(look.size());
    eachLong(look.size(), [&](std::size_t one) {
      auto& group = look[one];
      if (group.size() < 2) return;
      const Triple n = f.way[*std::max_element(group.begin(), group.end(), [&](auto a, auto b) { return f.size[a] < f.size[b]; })];
      std::stable_sort(group.begin(), group.end(), [&](auto a, auto b) { return dot(f.middle[a], n) < dot(f.middle[b], n); });
      const auto axes = plane(n);
      std::vector<Extent> span;
      std::vector<double> d;
      for (const auto g : group) { span.push_back(extentOf(place, f, g, axes)); d.push_back(dot(f.middle[g], n)); }
      for (std::size_t i = 0; i < group.size(); i++) {
        // faces that lean a little (they may, by a hundredth) differ more in the middle
        const double wide_ = 0.02 * std::max(span[i].high[0] - span[i].low[0], span[i].high[1] - span[i].low[1]);
        const auto last = static_cast<std::size_t>(std::upper_bound(d.begin(), d.end(), d[i] + CLOSE + MOST + std::min(wide_, 0.01)) - d.begin());
        for (std::size_t k = i + 1; k < last; k++) {
          const auto a = group[i], b = group[k];
          if (owner[a] == owner[b] || !overlap(span[i], span[k])) continue;
          const auto main = f.size[a] > f.size[b] ? a : b;
          const double above = dot(f.middle[b] - f.middle[a], f.way[main]);
          if (std::fabs(above) < CLOSE + MOST) found[one].push_back(a < b ? Clash{a, b, above} : Clash{b, a, -above});
        }
      }
    });
    for (const auto& some : found) for (const auto& pair : some) {
      const auto [at, fresh] = known.try_emplace(static_cast<std::uint64_t>(pair.a) << 32 | pair.b, out.size());
      if (fresh) out.push_back(pair); else out[at->second].above = pair.above;
    }
  }
  return out;
}

/** Moves the front of a sheet away from its back, where one part has both in one place. */
void sheets(std::vector<Corners>& place, const std::vector<Tri>& corners, const std::vector<std::uint32_t>& part, const std::vector<char>& use) {
  if (std::find(use.begin(), use.end(), 1) == use.end()) return;
  const Flats f = flats(place, corners, use);
  std::vector<std::uint32_t> owner(f.many()), big;
  for (std::size_t n = 0; n < f.rows.size(); n++) owner[f.face[n]] = part[f.rows[n]];
  for (std::uint32_t n = 0; n < f.many(); n++) if (f.size[n] > SPECK) big.push_back(n);
  std::stable_sort(big.begin(), big.end(), [&](auto a, auto b) { return owner[a] < owner[b]; });
  std::vector<std::size_t> starts;
  for (std::size_t n = 0; n < big.size(); n++) if (!n || owner[big[n]] != owner[big[n - 1]]) starts.push_back(n);
  starts.push_back(big.size());
  eachLong(starts.size() - 1, [&](std::size_t s) {
    std::unordered_set<std::uint32_t> done;
    for (std::size_t n = starts[s]; n < starts[s + 1]; n++) for (std::size_t k = n + 1; k < starts[s + 1]; k++) {
      const auto one = big[n], other = big[k];
      if (!(dot(f.way[other], f.way[one]) < -0.9999) || !(std::fabs(dot(f.middle[other] - f.middle[one], f.way[one])) < SMALL)) continue;
      const auto axes = plane(f.way[one]);
      const Extent a = extentOf(place, f, one, axes), b = extentOf(place, f, other, axes);
      bool apart_ = false;
      for (std::size_t c = 0; c < 2; c++) apart_ |= std::min(a.high[c], b.high[c]) - std::max(a.low[c], b.low[c]) < TOUCH;
      if (apart_) continue;
      const auto front = f.size[other] < f.size[one] ? other : one;
      if (!done.insert(front).second) continue;
      const Triple by = f.way[front] * (f.size[front] < LITTLE ? SMALL : GAP);
      for (std::uint32_t r = f.first[front]; r < f.first[front + 1]; r++) for (Triple& p : place[f.rows[f.order[r]]]) p = p + by;
    }
  });
}

}  // namespace

std::vector<std::uint32_t> islands(const std::vector<Tri>& corners, std::size_t points) {
  Groups all(points);
  for (const auto& t : corners) { all.join(static_cast<std::uint32_t>(t[0]), static_cast<std::uint32_t>(t[1])); all.join(static_cast<std::uint32_t>(t[1]), static_cast<std::uint32_t>(t[2])); }
  std::vector<std::uint32_t> out(corners.size());
  for (std::size_t n = 0; n < corners.size(); n++) out[n] = all.top(static_cast<std::uint32_t>(corners[n][0]));
  return out;
}

Flats flats(const std::vector<Corners>& place, const std::vector<Tri>& corners, const std::vector<char>& use) {
  Flats f;
  std::vector<Triple> across, way;
  std::vector<double> twice;
  for (std::size_t n = 0; n < place.size(); n++) {
    if (!use[n]) continue;
    const Triple c = cross(place[n][1] - place[n][0], place[n][2] - place[n][0]);
    const double d = norm(c);
    if (!(d > 1e-7)) continue;
    f.rows.push_back(static_cast<std::uint32_t>(n)); across.push_back(c); twice.push_back(d); way.push_back({c[0] / d, c[1] / d, c[2] / d});
  }
  const std::size_t many = f.rows.size();
  std::vector<Keyed> edges(3 * many);
  each(many, [&](std::size_t n) {
    const Tri& t = corners[f.rows[n]];
    for (std::size_t k = 0; k < 3; k++) {
      const auto a = static_cast<std::uint64_t>(t[k]), b = static_cast<std::uint64_t>(t[(k + 1) % 3]);
      edges[3 * n + k] = {std::min(a, b) << 32 | std::max(a, b), static_cast<std::uint32_t>(3 * n + k)};
    }
  });
  sortKeyed(edges);
  Groups same(many);
  for (std::size_t n = 0; n + 1 < edges.size(); n++) if (edges[n].key == edges[n + 1].key)
    if (const auto a = edges[n].at / 3, b = edges[n + 1].at / 3; dot(way[a], way[b]) > 0.99999) same.join(a, b);
  f.face.resize(many);
  std::vector<double> weight;
  for (std::uint32_t n = 0; n < many; n++) {
    const auto top = same.top(n);
    if (top == n) { f.face[n] = static_cast<std::uint32_t>(f.size.size()); f.size.push_back(0); f.way.push_back({}); f.middle.push_back({}); weight.push_back(0); }
    else f.face[n] = f.face[top];
    const auto k = f.face[n];
    const Corners& p = place[f.rows[n]];
    f.size[k] += twice[n] / 2;
    weight[k] += twice[n];
    for (std::size_t c = 0; c < 3; c++) { f.way[k][c] += across[n][c]; f.middle[k][c] += (p[0][c] + p[1][c] + p[2][c]) / 3 * twice[n]; }
  }
  for (std::size_t k = 0; k < f.many(); k++) {
    const double far = std::max(norm(f.way[k]), 1e-12);
    for (std::size_t c = 0; c < 3; c++) { f.way[k][c] /= far; f.middle[k][c] /= weight[k]; }
  }
  f.first.assign(f.many() + 1, 0);
  for (const auto k : f.face) f.first[k + 1]++;
  for (std::size_t k = 0; k < f.many(); k++) f.first[k + 1] += f.first[k];
  f.order.resize(many);
  auto at = f.first;
  for (std::uint32_t n = 0; n < many; n++) f.order[at[f.face[n]]++] = n;
  return f;
}

void apart(std::vector<Corners>& place, const std::vector<Tri>& corners, const std::vector<std::uint32_t>& part, const std::vector<char>& use, const std::vector<char>& first, std::size_t points) {
  const Flats f = flats(place, corners, use);
  const auto pairs = clashes(place, corners, part, f, points);
  std::vector<char> stays(f.many());
  for (std::size_t n = 0; n < f.rows.size(); n++) stays[f.face[n]] |= first[f.rows[n]];
  struct Rule { std::uint32_t low, high; double missing, share; };       // share: how much of what is missing the lower one moves
  std::vector<Rule> rules;
  for (const auto& [a, b, above] : pairs) {
    bool up = above > 0;
    if (std::fabs(above) <= LEVEL)                // level: walls and floors go below, else the larger, so nothing small is buried
      up = stays[a] != stays[b] ? stays[a] != 0 : f.size[a] != f.size[b] ? f.size[b] < f.size[a] : b > a;
    const auto low = up ? a : b, high = up ? b : a;
    const double gap = std::min(f.size[a], f.size[b]) < LITTLE ? SMALL : GAP;
    const double share = stays[low] > stays[high] ? 0.0 : stays[high] > stays[low] ? 1.0 : std::min(std::max(f.size[high] / (f.size[low] + f.size[high]), 0.05), 0.95);
    rules.push_back({low, high, gap - (up ? above : -above), share});
  }
  // All of them together, so that a whole stack of faces finds room: push apart what is too close, again and again.
  std::vector<double> moved(f.many(), 0.0);
  std::vector<char> met(f.many());
  std::vector<std::uint32_t> all;                 // in the order they come up
  const auto meet = [&](std::uint32_t n) { if (!met[n]) { met[n] = 1; all.push_back(n); } };
  for (const auto& r : rules) { meet(r.high); meet(r.low); }
  for (int turn = 0; turn < 400; turn++) {
    double worst = 0.0;
    for (const auto& [low, high, missing, share] : rules) {
      const double less = missing - moved[high] + moved[low];
      if (!(less > 1e-6)) continue;
      worst = std::max(worst, less);
      moved[low] = std::max(moved[low] - less * share, -MOST);
      moved[high] = std::min(moved[high] + less * (1.0 - share), MOST);
    }
    if (worst < 5e-6) break;
  }
  std::vector<Triple> move(points);
  std::vector<std::uint32_t> last(points, ~0U);   // a point goes along with a face once, however many triangles it has there
  for (const auto face : all) if (std::fabs(moved[face]) > 1e-7)
    for (std::uint32_t n = f.first[face]; n < f.first[face + 1]; n++) for (const auto p : corners[f.rows[f.order[n]]]) {
      const auto k = static_cast<std::size_t>(p);
      if (last[k] == face) continue;
      last[k] = face;
      move[k] = move[k] + f.way[face] * moved[face];
    }
  each(place.size(), [&](std::size_t n) { for (std::size_t c = 0; c < 3; c++) place[n][c] = place[n][c] + move[static_cast<std::size_t>(corners[n][c])]; });
  std::vector<char> loose(use.size());
  for (std::size_t n = 0; n < use.size(); n++) loose[n] = use[n] && !first[n];
  sheets(place, corners, part, loose);
}

}  // namespace maker
