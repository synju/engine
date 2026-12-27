#include "pieces.h"

#include <algorithm>
#include <bit>
#include <limits>
#include <map>
#include <memory>
#include <utility>

#include "leaves.h"
#include "light_c.h"

namespace maker {
namespace {

constexpr float PART = 2.5f;                      // large things are cut up in parts this wide, metres
constexpr double THROUGH = 0.3;                   // how far a hole goes into and out of its wall at most
constexpr double EDGE = 0.07;                     // what is on a wall belongs to its room
constexpr double WALL = 0.2;                      // and this near two rooms it is in the wall between them
constexpr std::size_t FLAT = COPIES.size();

/** For each point a bit for every room it is in, and one more for outside. None in the middle of a wall between rooms: a doorway shows that from both. */
std::vector<std::uint32_t> zonesOf(const Room& room, const std::vector<Row9>& points) {
  struct In { Box box; std::uint32_t bit; };
  std::vector<In> all;
  const std::size_t areas = room.place.areas.size();
  for (std::size_t n = 0; n < areas; n++) for (const auto& b : roomsOf(room.place.areas[n])) all.push_back({{b[0] - EDGE, b[1] - EDGE, b[2] + EDGE, b[3] + EDGE}, 1U << n});
  std::vector<std::uint32_t> out(points.size());
  each(points.size(), [&](std::size_t n) {
    const Row9& p = points[n];
    if (p[2] > -0.2 && p[2] < room.high + EDGE) for (const auto& [b, bit] : all) if (p[0] > b[0] && p[1] > b[1] && p[0] < b[2] && p[1] < b[3]) out[n] |= bit;
    if (out[n]) return;
    std::uint32_t near = 0;
    const double more = WALL - EDGE;
    if (p[2] > -0.2 && p[2] < room.high + EDGE) for (const auto& [b, bit] : all) if (p[0] > b[0] - more && p[1] > b[1] - more && p[0] < b[2] + more && p[1] < b[3] + more) near |= bit;
    if (std::popcount(near) < 2) out[n] = 1U << areas;
  });
  return out;
}

/** A thing that is like an earlier one, but for where it stands and what it is made of. */
struct Twin { std::int32_t thing, like, lights; std::uint32_t zone; std::array<float, 12> to; std::array<float, 6> box; std::vector<std::array<std::int32_t, 2>> kinds; };       // kinds: those of the other, and what it has instead
std::array<float, 12> across(const Place& to, const Place& from) {         // from one to the other
  const Place back = turnBack(from);
  std::array<float, 12> out{};
  for (std::size_t i = 0; i < 3; i++) {
    double off = to[4 * i + 3];
    for (std::size_t k = 0; k < 3; k++) {
      double sum = 0;
      for (std::size_t m = 0; m < 3; m++) sum += to[4 * i + m] * back[4 * m + k];
      out[4 * i + k] = static_cast<float>(sum); off -= sum * from[4 * k + 3];
    }
    out[4 * i + 3] = static_cast<float>(off);
  }
  return out;
}
/** How large it is made, on the whole; 0 for a mirror image. */
double sizeOf(const Place& m) {
  const double all = dot(cross({m[0], m[4], m[8]}, {m[1], m[5], m[9]}), {m[2], m[6], m[10]});
  return all > 0 ? std::cbrt(all) : 0;
}
/** Whether something made of one can share its shape with something made of the other: then only colours and pictures differ. */
bool alike(const Material& a, const Material& b) {
  const auto word = [](const Material& of, const char* name) { const Value* one = of.word(name); return one && one->text() ? *one->text() : std::string(); };
  const auto turned = [](const Material& of) { const Value* one = of.word("turn"); return one && one->yes(); };
  return word(a, "kind") == word(b, "kind") && a.glass == b.glass && a.leaf == b.leaf && a.glows == b.glows && a.scan == b.scan && a.art == b.art && a.number("size", 1.0) == b.number("size", 1.0) && turned(a) == turned(b);
}

/** Finds them, and takes their triangles and points out of the scene. Only what lies in one zone, and has no window shadows of its own, as those are cut to fit where it stands. */
std::vector<Twin> twins(Scene& s, std::vector<std::uint32_t>& zones, const Things& things, const Materials& materials) {
  const auto& all = things.all;
  std::vector<std::size_t> point(all.size() + 1);
  std::vector<char> fit(all.size()), gone(all.size());
  std::vector<double> size(all.size());
  std::vector<Twin> out;
  point[1] = things.buildingPoints;
  for (std::size_t n = 1; n < all.size(); n++) point[n + 1] = point[n] + all[n].data.point.size();
  eachLong(all.size(), [&](std::size_t n) {
    if (!n || n + 1 == all.size() || all[n].sort() != Sort::Other || !(size[n] = sizeOf(all[n].at))) return;
    const std::size_t a = point[n];
    bool same = point[n + 1] > a;
    for (std::size_t p = a; p < point[n + 1] && same; p++) same = s.chart[p] < 0 && zones[p] == zones[a] && (s.points[p][8] > 1.5f) == (s.points[a][8] > 1.5f);
    fit[n] = same;
  });
  std::map<const void*, std::vector<std::size_t>> known;
  for (std::size_t n = 1; n + 1 < all.size(); n++) {
    if (!fit[n]) continue;
    auto& others = known[all[n].data.point.data()];
    const bool out_ = s.points[point[n]][8] > 1.5f;
    bool found = false;
    for (const auto k : others) {
      if (out_ != (s.points[point[k]][8] > 1.5f) || size[n] > 2 * size[k] || size[k] > 2 * size[n]) continue;
      std::map<std::int32_t, std::int32_t> instead;
      bool same = true;
      for (std::size_t m = 0; m < all[n].kinds.size() && same; m++) {
        const auto [at, fresh] = instead.try_emplace(all[k].kinds[m], all[n].kinds[m]);
        same = at->second == all[n].kinds[m] && alike(materials.all[static_cast<std::size_t>(all[k].kinds[m])], materials.all[static_cast<std::size_t>(all[n].kinds[m])]);
      }
      if (!same) continue;
      Twin one{static_cast<std::int32_t>(n), static_cast<std::int32_t>(k), s.lightOf[point[n]] - s.lightOf[point[k]], zones[point[n]], across(all[n].at, all[k].at), {1e30f, 1e30f, 1e30f, -1e30f, -1e30f, -1e30f}, {}};
      for (const auto& [a, b] : instead) one.kinds.push_back({a, b});
      for (std::size_t p = point[n]; p < point[n + 1]; p++) for (std::size_t c = 0; c < 3; c++) { one.box[c] = std::min(one.box[c], s.points[p][c]); one.box[3 + c] = std::max(one.box[3 + c], s.points[p][c]); }
      out.push_back(std::move(one));
      gone[n] = 1; found = true;
      break;
    }
    if (!found) others.push_back(n);
  }
  if (out.empty()) return out;
  std::vector<std::int32_t> now(s.points.size());
  std::size_t kept = 0;
  for (std::size_t p = 0, n = 0; p < s.points.size(); p++) {
    while (n < all.size() && p >= point[n + 1]) n++;
    if (n < all.size() && gone[n]) continue;      // after the last thing come points of single surfaces
    now[p] = static_cast<std::int32_t>(kept);
    s.points[kept] = s.points[p]; s.lightOf[kept] = s.lightOf[p]; s.chart[kept] = s.chart[p]; zones[kept] = zones[p];
    kept++;
  }
  s.points.resize(kept); s.lightOf.resize(kept); s.chart.resize(kept); zones.resize(kept);
  kept = 0;
  const std::size_t drone = s.droneTri;
  for (std::size_t t = 0; t < s.triangles.size(); t++) {
    if (gone[static_cast<std::size_t>(s.whose[t])]) continue;
    if (t < drone) s.droneTri = kept + 1;
    Tri p = s.triangles[t];
    for (auto& one : p) one = now[static_cast<std::size_t>(one)];
    s.triangles[kept] = p; s.kindOf[kept] = s.kindOf[t]; s.whose[kept] = s.whose[t];
    kept++;
  }
  s.triangles.resize(kept); s.kindOf.resize(kept); s.whose.resize(kept);
  return out;
}

/** In which piece each triangle is, and in which zones. */
struct Sorted { std::vector<std::int32_t> piece; std::vector<std::uint32_t> zone; std::size_t pieces = 0; };
Sorted sortOut(const Scene& s, const std::vector<std::uint32_t>& zones, const std::vector<char>& leaf, std::size_t things) {
  const std::size_t many = s.droneTri;
  Sorted out;
  out.zone.resize(many);
  const auto at = [&](std::size_t t, std::size_t c) -> const Row9& { return s.points[static_cast<std::size_t>(s.triangles[t][c])]; };
  each(many, [&](std::size_t t) { const Tri& p = s.triangles[t]; out.zone[t] = zones[static_cast<std::size_t>(p[0])] & zones[static_cast<std::size_t>(p[1])] & zones[static_cast<std::size_t>(p[2])]; });
  std::vector<Flat3> low(things, {1e9f, 1e9f, 1e9f}), high(things, {-1e9f, -1e9f, -1e9f});
  std::vector<std::uint32_t> both(things, ~0U);
  for (std::size_t t = 0; t < many; t++) {
    const auto n = static_cast<std::size_t>(s.whose[t]);
    both[n] &= out.zone[t];
    for (std::size_t c = 0; c < 3; c++) for (std::size_t k = 0; k < 3; k++) { low[n][k] = std::min(low[n][k], at(t, c)[k]); high[n][k] = std::max(high[n][k], at(t, c)[k]); }
  }
  std::vector<char> large(things);
  for (std::size_t n = 0; n < things; n++) large[n] = n == 0 || std::max({high[n][0] - low[n][0], high[n][1] - low[n][1], high[n][2] - low[n][2]}) > 2 * PART;
  std::vector<Keyed> name(many);
  each(many, [&](std::size_t t) {
    const auto n = static_cast<std::size_t>(s.whose[t]);
    std::int64_t key = static_cast<std::int64_t>(n);
    if (!large[n]) out.zone[t] = both[n];
    for (std::size_t k = 0; k < 2; k++) key = key * 128 + (large[n] ? static_cast<std::int64_t>(std::floor((at(t, 0)[k] + at(t, 1)[k] + at(t, 2)[k]) / 3 / PART)) + 64 : 0);
    name[t] = {static_cast<std::uint64_t>(key * 4096 + out.zone[t]), static_cast<std::uint32_t>(t)};
  });
  for (std::size_t t = 1; t < many; t++) {        // a leaf that lies in two parts belongs to the first
    if (!leaf[t] || !leaf[t - 1] || s.kindOf[t] != s.kindOf[t - 1]) continue;
    bool follows = false;
    for (const auto a : s.triangles[t]) for (const auto b : s.triangles[t - 1]) follows |= a == b;
    if (follows) name[t].key = name[t - 1].key;
  }
  sortKeyed(name);
  out.piece.resize(many);
  for (std::size_t n = 0; n < many; n++) { if (n && name[n].key != name[n - 1].key) out.pieces++; out.piece[name[n].at] = static_cast<std::int32_t>(out.pieces); }
  if (many) out.pieces++;
  return out;
}

/** The order of some triangles by one number, then another, then as they were. */
std::vector<std::uint32_t> orderBy(std::size_t many, const std::vector<std::int32_t>& first, const std::vector<std::int32_t>& then) {
  std::vector<Keyed> keys(many);
  each(many, [&](std::size_t n) { keys[n] = {static_cast<std::uint64_t>(first[n]) << 32 | static_cast<std::uint32_t>(then[n]), static_cast<std::uint32_t>(n)}; });
  sortKeyed(keys);
  std::vector<std::uint32_t> out(many);
  each(many, [&](std::size_t n) { out[n] = keys[n].at; });
  return out;
}

/** What coarse.c makes of everything but leaves. */
struct Simple {
  std::vector<Tri> tri;
  std::vector<std::int32_t> kind, copyOf;         // copyOf: the piece, times the number of copies, plus which copy
  std::vector<std::int32_t> many;                 // for each piece and copy: how many triangles, or -1 when the one before does
  std::vector<std::int32_t> like;                 // of each new point: the old one it is like
  std::vector<Flat3> at;
};
Simple simplified(const Scene& s, const Sorted& sorted, const std::vector<char>& leaf) {
  Simple out;
  const std::size_t pieces = sorted.pieces;
  std::vector<Tri> tri;
  std::vector<std::int32_t> kind, begin(pieces + 1);
  for (const auto t : orderBy(sorted.piece.size(), sorted.piece, s.kindOf)) {
    if (leaf[t]) continue;                        // leaves have copies of their own
    tri.push_back(s.triangles[t]); kind.push_back(s.kindOf[t]);
    begin[static_cast<std::size_t>(sorted.piece[t]) + 1]++;
  }
  for (std::size_t n = 0; n < pieces; n++) begin[n + 1] += begin[n];
  std::vector<std::int32_t> news(pieces * FLAT);
  out.many.resize(pieces * FLAT);
  SimpleCopy* made = coarse(s.points.data()->data(), tri.data()->data(), kind.data(), begin.data(), static_cast<int>(pieces), COPIES.data(), static_cast<int>(FLAT), out.many.data(), news.data());
  if (!made) throw std::runtime_error("no memory for the simpler copies");
  std::size_t total = 0, fresh = 0;
  for (const auto n : out.many) total += static_cast<std::size_t>(std::max(n, 0));
  for (const auto n : news) fresh += static_cast<std::size_t>(n);
  tri = {}; kind = {};
  out.tri.resize(total + 1); out.kind.resize(total + 1); out.like.resize(fresh + 1); out.at.resize(fresh + 1);
  coarse_take(made, static_cast<int>(pieces * FLAT), static_cast<int>(s.points.size()), out.tri.data()->data(), out.kind.data(), out.like.data(), out.at.data()->data());
  out.tri.resize(total); out.kind.resize(total); out.like.resize(fresh); out.at.resize(fresh);
  for (std::size_t n = 0; n < out.many.size(); n++) out.copyOf.insert(out.copyOf.end(), static_cast<std::size_t>(std::max(out.many[n], 0)), static_cast<std::int32_t>(n));
  return out;
}

/** More points like old ones, but elsewhere. */
void addPoints(Scene& s, const std::vector<std::int32_t>& like, const std::vector<Flat3>& at) {
  const std::size_t from = s.points.size(), many = from + like.size();
  s.points.reserve(many); s.lightOf.reserve(many); s.chart.reserve(many);
  for (std::size_t n = 0; n < like.size(); n++) {
    const auto p = static_cast<std::size_t>(like[n]);
    Row9 row = s.points[p];
    for (std::size_t k = 0; k < 3; k++) row[k] = at[n][k];
    s.points.push_back(row); s.lightOf.push_back(std::int32_t{s.lightOf[p]}); s.chart.push_back(std::int32_t{s.chart[p]});
  }
}

/** In the simpler copies a triangle may lie across two flat surfaces, or half on one. It has to be on one of them all in all, as the places in shade.bin on the
 *  way from one to the other are something else: so it gets corners of its own. */
void onOne(Scene& s, std::size_t whole_) {
  const auto on = [&](const Tri& t) { return Tri{s.chart[static_cast<std::size_t>(t[0])], s.chart[static_cast<std::size_t>(t[1])], s.chart[static_cast<std::size_t>(t[2])]}; };
  std::vector<std::size_t> rows;
  for (std::size_t t = whole_; t < s.triangles.size(); t++) if (const Tri of = on(s.triangles[t]); of[0] != of[1] || of[0] != of[2]) rows.push_back(t);
  const std::size_t many = s.points.size() + 3 * rows.size();
  s.points.reserve(many); s.lightOf.reserve(many); s.chart.reserve(many);
  for (const auto t : rows) {
    Tri& tri = s.triangles[t];
    const Tri of = on(tri);
    for (auto& p : tri) {
      const auto k = static_cast<std::size_t>(p);
      p = static_cast<std::int32_t>(s.points.size());
      s.points.push_back(Row9(s.points[k])); s.lightOf.push_back(std::int32_t{s.lightOf[k]}); s.chart.push_back(std::max({of[0], of[1], of[2]}));
    }
  }
}

}  // namespace

Pieces cutUp(Scene& s, const Things& things_, const Room& room, const Materials& materials) {
  Pieces out;
  std::vector<std::uint32_t> zones = zonesOf(room, s.points);
  const std::vector<Twin> others = twins(s, zones, things_, materials);
  const std::size_t drone = s.droneTri, whole_ = s.triangles.size(), kinds = static_cast<std::size_t>(*std::max_element(s.kindOf.begin(), s.kindOf.end())) + 1;
  const std::size_t things = static_cast<std::size_t>(*std::max_element(s.whose.begin(), s.whose.end())) + 1;
  std::vector<char> leaf(drone);
  for (std::size_t t = 0; t < drone; t++) leaf[t] = materials.all[static_cast<std::size_t>(s.kindOf[t])].leaf;
  const Sorted sorted = sortOut(s, zones, leaf, things);
  zones = {};
  std::vector<std::vector<std::int32_t>> piecesOf(things);                 // and of those with twins: which points
  std::vector<std::array<std::int32_t, 2>> pointsOf(things, {std::numeric_limits<std::int32_t>::max(), -1});
  {
    std::vector<char> twice(things), known(sorted.pieces);
    for (const auto& one : others) twice[static_cast<std::size_t>(one.like)] = 1;
    for (std::size_t t = 0; t < drone; t++) {
      const auto n = static_cast<std::size_t>(s.whose[t]);
      if (!twice[n]) continue;
      if (!std::exchange(known[static_cast<std::size_t>(sorted.piece[t])], 1)) piecesOf[n].push_back(sorted.piece[t]);
      for (const auto p : s.triangles[t]) { pointsOf[n][0] = std::min(pointsOf[n][0], p); pointsOf[n][1] = std::max(pointsOf[n][1], p); }
    }
  }
  s.whose = {};
  const std::size_t pieces = sorted.pieces;

  // The rows of a piece and material: from which triangle, how many, for all of it and each copy. Where a copy is none, the one before does.
  using Run = std::array<std::int32_t, 2>;
  std::vector<std::array<Run, 1 + FLAT>> rows(pieces * kinds);
  const auto rowOf = [&](std::int32_t kind, std::int32_t piece) { return static_cast<std::size_t>(kind) * pieces + static_cast<std::size_t>(piece); };
  const auto count = [&](std::size_t row, std::size_t level, std::size_t at) { Run& p = rows[row][level]; if (!p[1]++) p[0] = static_cast<std::int32_t>(at); };

  // First everything as it is, by material and piece, then the drone.
  std::vector<Tri> triangles;
  std::vector<std::int32_t> kindOf;
  triangles.reserve(2 * whole_); kindOf.reserve(whole_);
  for (const auto t : orderBy(drone, s.kindOf, sorted.piece)) { count(rowOf(s.kindOf[t], sorted.piece[t]), 0, triangles.size()); triangles.push_back(s.triangles[t]); kindOf.push_back(s.kindOf[t]); }
  for (const auto t : ordered(whole_ - drone, [&](std::uint32_t a, std::uint32_t b) { return s.kindOf[drone + a] < s.kindOf[drone + b]; })) { triangles.push_back(s.triangles[drone + t]); kindOf.push_back(s.kindOf[drone + t]); }

  const std::size_t old = s.points.size();
  std::vector<std::int32_t> like;
  std::vector<Flat3> at;
  {
    Simple simple = simplified(s, sorted, leaf);
    const auto order = orderBy(simple.tri.size(), simple.copyOf, simple.kind);        // by piece, copy, material
    for (std::size_t level = 0; level < FLAT; level++) {
      for (std::size_t n = 0; n < rows.size(); n++) rows[n][level + 1] = simple.many[n % pieces * FLAT + level] >= 0 ? Run{} : rows[n][level];
      for (std::size_t n = 0; n < order.size(); n++) {
        const std::int32_t copy = simple.copyOf[order[n]];
        if (static_cast<std::size_t>(copy) % FLAT == level) count(rowOf(simple.kind[order[n]], copy / static_cast<std::int32_t>(FLAT)), level + 1, whole_ + n);
      }
    }
    for (const auto n : order) triangles.push_back(simple.tri[n]);
    like = std::move(simple.like); at = std::move(simple.at);
  }
  std::vector<std::uint32_t> some;
  std::vector<std::int32_t> its;
  for (std::uint32_t t = 0; t < drone; t++) if (leaf[t]) { some.push_back(t); its.push_back(sorted.piece[t]); }
  if (!some.empty()) {
    const Leaves leaves = fewer(s, some, its, materials);
    const auto from = static_cast<std::int32_t>(old + like.size());
    for (std::size_t level = 0; level < FLAT; level++) {
      const auto& copy = leaves.copies[level];
      std::size_t last = rows.size();
      for (const auto k : orderBy(copy.tri.size(), copy.kind, copy.piece)) {
        const std::size_t row = rowOf(copy.kind[k], copy.piece[k]);
        if (row != last) rows[row][level + 1] = {};
        last = row;
        count(row, level + 1, triangles.size());
        Tri tri = copy.tri[k];
        for (auto& p : tri) p = p < 0 ? -1 - p : p + from;
        triangles.push_back(tri);
      }
    }
    append(like, leaves.like); append(at, leaves.at);
  }

  // Around each piece, and where it is.
  out.box.assign(pieces, {1e30f, 1e30f, 1e30f, -1e30f, -1e30f, -1e30f});
  std::vector<std::uint32_t> zone(pieces);
  for (std::size_t t = 0; t < drone; t++) {
    const auto n = static_cast<std::size_t>(sorted.piece[t]);
    zone[n] = sorted.zone[t];
    for (const auto p : s.triangles[t]) for (std::size_t k = 0; k < 3; k++) {
      const float x = s.points[static_cast<std::size_t>(p)][k];
      out.box[n][k] = std::min(out.box[n][k], x); out.box[n][3 + k] = std::max(out.box[n][3 + k], x);
    }
  }
  for (const auto z : zone) out.zone.push_back(std::has_single_bit(z) ? std::countr_zero(z) : -1);
  for (std::size_t n = 0; n < rows.size(); n++) {
    if (!rows[n][0][1]) continue;
    std::array<std::int32_t, 2 + 2 * (1 + FLAT)> row = {static_cast<std::int32_t>(n / pieces), static_cast<std::int32_t>(n % pieces)};
    const bool glass = materials.all[n / pieces].glass;                    // stays as it is
    for (std::size_t level = 0; level <= FLAT; level++) for (std::size_t k = 0; k < 2; k++) row[2 + 2 * level + k] = rows[n][glass ? 0 : level][k];
    out.rows.push_back(row);
  }
  // What is there once more, in the same order of rows: a viewer puts them side by side.
  std::vector<std::vector<std::size_t>> rowsOf(pieces);
  for (std::size_t n = 0; n < out.rows.size(); n++) rowsOf[static_cast<std::size_t>(out.rows[n][1])].push_back(n);
  for (const auto& one : others) {
    const auto k = static_cast<std::size_t>(one.like);
    for (const auto piece : piecesOf[k]) {
      const auto p = static_cast<std::size_t>(piece);
      auto box = one.box;
      if (piecesOf[k].size() > 1) {               // only a part of it: around the corners of that part
        const auto of = out.box[p];
        box = {1e30f, 1e30f, 1e30f, -1e30f, -1e30f, -1e30f};
        for (std::size_t n = 0; n < 8; n++) for (std::size_t c = 0; c < 3; c++) {
          const float x = one.to[4 * c] * of[n & 1 ? 3 : 0] + one.to[4 * c + 1] * of[n & 2 ? 4 : 1] + one.to[4 * c + 2] * of[n & 4 ? 5 : 2] + one.to[4 * c + 3];
          box[c] = std::min(box[c], x); box[3 + c] = std::max(box[3 + c], x);
        }
      }
      for (const auto n : rowsOf[p]) {
        auto row = out.rows[n];
        for (const auto& [was, is] : one.kinds) if (was == out.rows[n][0]) row[0] = is;
        row[1] = static_cast<std::int32_t>(out.zone.size());
        out.rows.push_back(row);
      }
      out.zone.push_back(std::has_single_bit(one.zone) ? std::countr_zero(one.zone) : -1);
      out.box.push_back(box);
      out.placed.push_back({piece, one.lights, one.to, pointsOf[k][0], pointsOf[k][1] - pointsOf[k][0] + 1});
    }
  }
  out.whole = whole_;
  for (std::size_t n = 0; n <= materials.all.size(); n++) out.starts.push_back(static_cast<std::int32_t>(std::lower_bound(kindOf.begin(), kindOf.end(), static_cast<std::int32_t>(n)) - kindOf.begin()));
  s.kindOf = {}; s.sortOf = {};
  s.triangles = std::move(triangles);
  addPoints(s, like, at);
  like = {}; at = {};
  onOne(s, whole_);
  return out;
}

Value waysOf(const Room& room) {
  Value::List found;
  const int outside = static_cast<int>(room.place.areas.size());
  const auto add = [&](int a, int b, const Triple& middle, const Triple& way, Triple half) {
    for (std::size_t k = 0; k < 3; k++) half[k] = half[k] + 0.05 + std::fabs(way[k]) * THROUGH;
    found.push_back(Value::Dict{{"from", a}, {"to", b}, {"way", way}, {"low", middle - half}, {"high", middle + half}});
  };
  std::map<int, int> seen;                        // from which room each doorway was met first
  for (const auto& w : room.walls) for (const auto& h : w.holes) {
    const Place m = room.onWall(w.number, h.x, h.low + h.tall / 2);
    const Triple middle = {m[3], m[7], m[11]}, way = {m[1], m[5], 0}, half = {std::fabs(m[0]) * h.wide / 2, std::fabs(m[4]) * h.wide / 2, h.tall / 2};
    if (h.what != What::Opening) add(w.area, outside, middle, way, half);
    else if (const auto [at, fresh] = seen.try_emplace(h.which, w.area); !fresh) add(at->second, w.area, middle, {-way[0], -way[1], -way[2]}, half);      // both rooms have a wall there
  }
  for (const auto& one : room.windows) if (one.down) for (int n = 0; n < outside; n++) {
    const Box& b = room.place.areas[static_cast<std::size_t>(n)].box;
    if (b[0] < one.at[0] && one.at[0] < b[2] && b[1] < one.at[1] && one.at[1] < b[3]) add(n, outside, one.at, {0, 0, 1}, {one.size[0] / 2, one.size[1] / 2, 0});
  }
  return found;
}

}  // namespace maker
