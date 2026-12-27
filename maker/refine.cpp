#include "refine.h"

#include <limits>
#include <stdexcept>
#include <unordered_map>

#include "apart.h"

namespace maker {
namespace {

constexpr double FINE = 0.075;                    // longest edge allowed, metres
constexpr double COARSE = 0.45;                   // the same for slivers, such as a floor board's rounded edge
constexpr double NARROW = 0.045;                  // what counts as a sliver
constexpr double OUTDOORS = 0.3;                  // and outside, where the light hardly changes
constexpr double SHARE = 0.01;                    // points this near each other, facing alike, share their light
constexpr float TOUCH = 0.0015f;                   // and those this near always do, see touching

using Corner = Soup::Corner;
using Three = std::array<Corner, 3>;
struct Cuts { std::vector<Three> tri; std::vector<std::int32_t> slot; };

Flat3 less(const Corner& a, const Corner& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
float far(const Flat3& a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }
Corner half(const Corner& a, const Corner& b) { Corner m; for (std::size_t n = 0; n < 9; n++) m[n] = (a[n] + b[n]) / 2; return m; }

double limitOf(const Three& t, Shell shell) {
  if (shell == Shell::Unseen) return 99;          // what only keeps light out needs no detail
  if (shell == Shell::Outside) return OUTDOORS;
  const float longest = std::max({far(less(t[0], t[2])), far(less(t[1], t[0])), far(less(t[2], t[1]))});
  const Flat3 a = less(t[1], t[0]), b = less(t[2], t[0]);
  const float twice = far({a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]});
  return twice / std::max(longest, 1e-9f) < static_cast<float>(NARROW) ? COARSE : FINE;
}

/** Which edges are too long, a bit each: 1 from the first corner to the second and so on. An edge that is cut is cut on both of its sides. */
std::vector<std::uint8_t> longOnes(const std::vector<Three>& soup, const std::vector<double>& limit) {
  std::vector<std::uint8_t> out(soup.size()), maybe(soup.size());
  const auto name = [&](std::size_t n, std::size_t k) {                    // an edge is known by its middle and its length
    const Corner &a = soup[n][k], &b = soup[n][(k + 1) % 3];
    Hash h;
    for (std::size_t c = 0; c < 3; c++) h.add(static_cast<double>((a[c] + b[c]) / 2) / 2e-4);
    h.add(static_cast<double>(far(less(a, b))) / 2e-4);
    return h.key;
  };
  each(soup.size(), [&](std::size_t n) {
    for (std::size_t k = 0; k < 3; k++) {
      const float length_ = far(less(soup[n][k], soup[n][(k + 1) % 3]));
      if (static_cast<double>(length_) > limit[n]) out[n] = static_cast<std::uint8_t>(out[n] | 1 << k);
      else if (length_ > static_cast<float>(FINE)) maybe[n] = static_cast<std::uint8_t>(maybe[n] | 1 << k);
    }
  });
  std::vector<std::uint64_t> cut;
  for (std::size_t n = 0; n < soup.size(); n++) for (std::size_t k = 0; k < 3; k++) if (out[n] >> k & 1) cut.push_back(name(n, k));
  std::sort(cut.begin(), cut.end());
  cut.erase(std::unique(cut.begin(), cut.end()), cut.end());
  if (!cut.empty()) each(soup.size(), [&](std::size_t n) {
    for (std::size_t k = 0; k < 3; k++) if (maybe[n] >> k & 1 && std::binary_search(cut.begin(), cut.end(), name(n, k))) out[n] = static_cast<std::uint8_t>(out[n] | 1 << k);
  });
  return out;
}

/** Cuts long edges in half until none is left. */
Cuts refine(const Soup& from) {
  std::vector<Three> soup = from.tri;
  std::vector<std::int32_t> slot = from.slot;
  std::vector<double> limit(soup.size());
  each(soup.size(), [&](std::size_t n) { limit[n] = limitOf(soup[n], from.shell[n]); });
  Cuts done;
  while (!soup.empty()) {
    const auto cut = longOnes(soup, limit);
    // In which rows each kind of cut is: one long edge, starting there; two, the short one starting there; all three.
    std::array<std::vector<std::uint32_t>, 7> rows;
    for (std::uint32_t n = 0; n < soup.size(); n++) {
      if (!cut[n]) { done.tri.push_back(soup[n]); done.slot.push_back(slot[n]); }
      else if (cut[n] == 7) rows[6].push_back(n);
      else if (cut[n] == 1 || cut[n] == 2 || cut[n] == 4) rows[cut[n] == 4 ? 2 : cut[n] - 1U].push_back(n);
      else rows[cut[n] == 6 ? 3 : cut[n] == 5 ? 4 : 5].push_back(n);
    }
    std::vector<Three> next;
    std::vector<std::int32_t> nextSlot;
    std::vector<double> nextLimit;
    const auto add = [&](const std::vector<std::uint32_t>& of, auto make) {
      const std::size_t at = next.size();
      next.resize(at + of.size()); nextSlot.resize(at + of.size()); nextLimit.resize(at + of.size());
      each(of.size(), [&](std::size_t n) { next[at + n] = make(soup[of[n]]); nextSlot[at + n] = slot[of[n]]; nextLimit[at + n] = limit[of[n]]; });
    };
    for (std::size_t turn = 0; turn < 3; turn++) {
      const std::size_t q = (turn + 1) % 3, r = (turn + 2) % 3;
      add(rows[turn], [=](const Three& t) { return Three{t[turn], half(t[turn], t[q]), t[r]}; });
      add(rows[turn], [=](const Three& t) { return Three{half(t[turn], t[q]), t[q], t[r]}; });
      const auto& two = rows[3 + turn];
      add(two, [=](const Three& t) { return Three{half(t[q], t[r]), t[r], half(t[r], t[turn])}; });
      add(two, [=](const Three& t) { return Three{t[turn], t[q], half(t[q], t[r])}; });
      add(two, [=](const Three& t) { return Three{t[turn], half(t[q], t[r]), half(t[r], t[turn])}; });
    }
    add(rows[6], [](const Three& t) { return Three{t[0], half(t[0], t[1]), half(t[2], t[0])}; });
    add(rows[6], [](const Three& t) { return Three{half(t[0], t[1]), t[1], half(t[1], t[2])}; });
    add(rows[6], [](const Three& t) { return Three{half(t[2], t[0]), half(t[1], t[2]), t[2]}; });
    add(rows[6], [](const Three& t) { return Three{half(t[0], t[1]), half(t[1], t[2]), half(t[2], t[0])}; });
    soup = std::move(next); slot = std::move(nextSlot); limit = std::move(nextLimit);
  }
  return done;
}

std::uint8_t small(std::int32_t slot) {
  if (slot > 255) throw std::runtime_error("the building is made of too many materials");
  return static_cast<std::uint8_t>(slot);
}

/** Moves what lies in one plane a little apart, and says which flat faces there are. */
std::vector<Row7> level(Soup& soup) {
  const std::size_t many = soup.tri.size();
  std::vector<Corners> place(many);
  std::vector<char> use(many), first(many);
  each(many, [&](std::size_t n) {
    for (std::size_t c = 0; c < 3; c++) place[n][c] = wide(soup.tri[n][c].data());
    use[n] = soup.shell[n] != Shell::Unseen; first[n] = use[n];
  });
  if (std::find(use.begin(), use.end(), 1) == use.end()) return {};
  apart(place, soup.point, islands(soup.point, static_cast<std::size_t>(soup.points)), use, first, static_cast<std::size_t>(soup.points));
  each(many, [&](std::size_t n) { for (std::size_t c = 0; c < 3; c++) for (std::size_t k = 0; k < 3; k++) soup.tri[n][c][k] = static_cast<float>(place[n][c][k]); });
  const Flats f = flats(place, soup.point, use);
  std::vector<double> reach(f.many());
  for (std::size_t n = 0; n < f.rows.size(); n++) for (const auto& p : place[f.rows[n]]) reach[f.face[n]] = std::max(reach[f.face[n]], norm(p - f.middle[f.face[n]]));
  std::vector<Row7> out;
  for (std::size_t k = 0; k < f.many(); k++) if (f.size[k] > 5e-7) {
    Row7 row{};
    for (std::size_t c = 0; c < 3; c++) { row[c] = static_cast<float>(f.way[k][c]); row[3 + c] = static_cast<float>(f.middle[k][c]); }
    row[6] = static_cast<float>(reach[k]);
    out.push_back(row);
  }
  return out;
}

/** Joins points that are the same in everything. Those from before the cutting count too: Python keeps them, and the order of all depends on it. */
void join(Made& made, const Cuts& cut, const Soup& soup) {
  const std::size_t fine = cut.tri.size() * 3, many = fine + soup.tri.size() * 3;
  const auto row = [&](std::size_t n) -> const Corner& { return n < fine ? cut.tri[n / 3][n % 3] : soup.tri[(n - fine) / 3][n % 3]; };
  const Welded same = weld(many, [&](std::size_t n, Hash& h) {
    constexpr std::array<double, 9> STEPS = {2e-5, 2e-5, 2e-5, 0.01, 0.01, 0.01, 2e-4, 2e-4, 0.5};
    const Corner& p = row(n);
    for (std::size_t k = 0; k < 9; k++) h.add(static_cast<double>(p[k]) / STEPS[k]);
    h.add(n < fine ? cut.slot[n / 3] : soup.slot[(n - fine) / 3]);
  });
  made.point.resize(same.first.size());
  each(same.first.size(), [&](std::size_t n) { made.point[n] = row(same.first[n]); });
  for (std::size_t n = 0; n < fine; n += 3) {
    const Tri t = {same.back[n], same.back[n + 1], same.back[n + 2]};
    if (t[0] == t[1] || t[1] == t[2] || t[2] == t[0]) continue;
    made.tri.push_back(t); made.slot.push_back(small(cut.slot[n / 3]));
  }
}

/** Points share their light when they lie in the same square of SHARE. Where two pieces of a wall meet at a round number, say 55 cm, that is
 *  just where a square ends: rounding then puts the edge of one in another square than that of the other, and the light breaks along the seam.
 *  So squares with points that touch, face alike and are of the same stuff become one. facing: of each point its way, rounded, and its stuff. */
template <class Place, class Facing> void touching(Welded& sites, std::size_t many, Place place, Facing facing) {
  const auto cell = [](float x) { return static_cast<std::int64_t>(std::floor(x / TOUCH)); };
  const auto name = [](std::int64_t x, std::int64_t y, std::int64_t z) { return static_cast<std::uint64_t>(x & 0x1fffff) << 42 | static_cast<std::uint64_t>(y & 0x1fffff) << 21 | static_cast<std::uint64_t>(z & 0x1fffff); };
  constexpr std::uint32_t NONE = ~0u;
  std::unordered_map<std::uint64_t, std::uint32_t> last;
  last.reserve(many);
  std::vector<std::uint32_t> before(many, NONE);
  Groups groups(sites.first.size());
  for (std::uint32_t n = 0; n < many; n++) {
    const float* p = place(n);
    const std::int64_t x = cell(p[0]), y = cell(p[1]), z = cell(p[2]);
    for (std::int64_t k = 0; k < 27; k++) {
      const auto found = last.find(name(x + k % 3 - 1, y + k / 3 % 3 - 1, z + k / 9 - 1));
      if (found == last.end()) continue;
      for (std::uint32_t m = found->second; m != NONE; m = before[m])
        if (sites.back[m] != sites.back[n] && far({p[0] - place(m)[0], p[1] - place(m)[1], p[2] - place(m)[2]}) < TOUCH && facing(m) == facing(n)) groups.join(static_cast<std::uint32_t>(sites.back[m]), static_cast<std::uint32_t>(sites.back[n]));
    }
    std::uint32_t& own = last.try_emplace(name(x, y, z), NONE).first->second;
    before[n] = own; own = n;
  }
  std::vector<std::int32_t> number(sites.first.size());
  std::vector<std::uint32_t> kept;
  for (std::uint32_t k = 0; k < number.size(); k++) {
    if (groups.top(k) == k) { number[k] = static_cast<std::int32_t>(kept.size()); kept.push_back(sites.first[k]); }
    else number[k] = number[groups.top(k)];       // the least of them, so it has its number already
  }
  for (std::int32_t& one : sites.back) one = number[static_cast<std::size_t>(one)];
  sites.first = std::move(kept);
}

/** Where to measure light: on the outermost surface there (a print hides the board behind it), at a corner of its largest triangle, a little inside that and above it. */
void measure(Made& made) {
  const auto& point = made.point;
  const Welded spots = weld(point.size(), [&](std::size_t n, Hash& h) { for (std::size_t k = 0; k < 6; k++) h.add(static_cast<double>(point[n][k]) / (k < 3 ? 2e-4 : 0.02)); });
  made.spot = spots.back;
  const auto at = [&](std::int32_t p) { return wide(point[static_cast<std::size_t>(p)].data()); };
  const auto over = [&](std::size_t t) { const Triple a = at(made.tri[t][0]); return cross(at(made.tri[t][1]) - a, at(made.tri[t][2]) - a); };
  std::vector<double> area(made.tri.size());
  each(area.size(), [&](std::size_t t) { area[t] = norm(over(t)); });
  std::vector<std::uint32_t> best(point.size());  // for every point the corner of its largest triangle
  std::vector<char> met(point.size());
  for (std::uint32_t n = 0; n < 3 * area.size(); n++) {
    const auto p = static_cast<std::size_t>(made.tri[n / 3][n % 3]);
    if (!met[p] || area[n / 3] > area[best[p] / 3]) { met[p] = 1; best[p] = n; }
  }
  const auto& one = spots.first;
  Welded sites = weld(one.size(), [&](std::size_t n, Hash& h) {
    const Row9& p = point[one[n]];
    for (std::size_t k = 0; k < 3; k++) h.add(static_cast<double>(std::floor(p[k] / static_cast<float>(SHARE))));
    for (std::size_t k = 3; k < 6; k++) h.add(static_cast<double>(std::nearbyint(p[k] / 0.35f)));
    h.add(made.slot[best[one[n]] / 3]);
  });
  touching(sites, one.size(), [&](std::uint32_t n) { return point[one[n]].data(); }, [&](std::uint32_t n) {
    const Row9& p = point[one[n]];
    return std::array<int, 4>{static_cast<int>(std::nearbyint(p[3] / 0.35f)), static_cast<int>(std::nearbyint(p[4] / 0.35f)), static_cast<int>(std::nearbyint(p[5] / 0.35f)), made.slot[best[one[n]] / 3]};
  });
  made.site = sites.back;
  std::vector<std::uint32_t> chosen(sites.first.size());
  std::vector<float> out(chosen.size(), -std::numeric_limits<float>::infinity());
  std::vector<double> large(chosen.size());
  for (std::size_t n = 0; n < one.size(); n++) {
    const Row9& p = point[one[n]];
    const float up = std::nearbyint((p[0] * p[3] + p[1] * p[4] + p[2] * p[5]) / 1e-4f);
    const auto k = static_cast<std::size_t>(sites.back[n]);
    const double size = area[best[one[n]] / 3];
    if (up < out[k] || (up == out[k] && size < large[k])) continue;        // of equal ones the last
    out[k] = up; large[k] = size; chosen[k] = best[one[n]];
  }
  made.probe.resize(chosen.size()); made.probeSlot.resize(chosen.size());
  each(chosen.size(), [&](std::size_t n) {
    const std::size_t t = chosen[n] / 3;
    const std::int32_t p = made.tri[t][chosen[n] % 3];
    const Triple start = at(p), way = over(t), sum = at(made.tri[t][0]) + at(made.tri[t][1]) + at(made.tri[t][2]);
    const double long_ = norm(way) + 1e-15;
    const Triple inward = Triple{sum[0] / 3, sum[1] / 3, sum[2] / 3} - start;
    const double away = norm(inward) + 1e-12;
    Row7& row = made.probe[n];
    for (std::size_t k = 0; k < 3; k++) {
      row[k] = static_cast<float>(start[k] + inward[k] / away * std::min(away * 0.3, 0.002) + way[k] / long_ * 2e-4);
      row[3 + k] = point[static_cast<std::size_t>(p)][3 + k];
    }
    row[6] = static_cast<float>(std::sqrt(area[t]));
    made.probeSlot[n] = made.slot[t];
  });
}

}  // namespace

Made prepare(Soup soup) {
  Made made;
  made.face = level(soup);
  {
    const Cuts cut = refine(soup);
    join(made, cut, soup);
  }
  soup = {};
  measure(made);
  return made;
}

}  // namespace maker
