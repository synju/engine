#include "leaves.h"

#include <algorithm>

namespace maker {
namespace {

/** One leaf: some triangles in a row, from where it is attached to its end. */
struct OneLeaf {
  Tri one{}, two{};                               // what it becomes
  bool both = false, whole = false;               // whether it needs two; whether it is never left out
  std::int32_t kind = 0, piece = 0;
};

OneLeaf simpler(const std::vector<Row9>& points, const std::vector<Tri>& tri) {
  OneLeaf leaf;
  const Tri &first = tri.front(), &last = tri.back();
  const auto at = [&](std::int32_t p) -> const Row9& { return points[static_cast<std::size_t>(p)]; };
  const bool blunt = std::fabs(at(first[0])[7] - at(first[1])[7]) < 1e-3f, wide_ = std::fabs(at(last[1])[7] - at(last[2])[7]) < 1e-3f;
  // A pointed one is its widest place and both ends, one that begins wide a triangle, a petal two.
  leaf.one = blunt ? Tri{first[0], first[1], wide_ ? last[1] : last[2]} : first;
  leaf.two = blunt ? Tri{first[0], last[1], last[2]} : Tri{first[2], first[1], last[2]};
  leaf.both = (!blunt || wide_) && tri.size() > 1;
  if (blunt || tri.size() <= 4) return leaf;
  // That widest place: of the corners on each side, the one furthest from the line between both ends.
  const auto highest = [&](auto much) {           // the last of those that have as much
    std::int32_t best = tri[0][0];
    float most = much(best);
    for (const auto& t : tri) for (const auto p : t) if (const float m = much(p); m >= most) { most = m; best = p; }
    return best;
  };
  const std::int32_t low = highest([&](std::int32_t p) { return -at(p)[7]; }), high = highest([&](std::int32_t p) { return at(p)[7]; });
  const Row9 &from = at(low), &to = at(high);
  Flat3 line = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const float far = std::sqrt(line[0] * line[0] + line[1] * line[1] + line[2] * line[2]) + 1e-12f;
  for (float& x : line) x /= far;
  const auto side = [&](float way) {
    return highest([&](std::int32_t p) {
      const Row9& q = at(p);
      const float across = q[6] - std::floor(q[6]) - 0.5f;
      if (!(across * way > 0.2f)) return -1.0f;
      const Flat3 off = {q[0] - from[0], q[1] - from[1], q[2] - from[2]};
      const float along = off[0] * line[0] + off[1] * line[1] + off[2] * line[2];
      const Flat3 out = {off[0] - along * line[0], off[1] - along * line[1], off[2] - along * line[2]};
      return std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    });
  };
  const std::int32_t right = side(1), left = side(-1);
  leaf.one = {low, right, left};
  leaf.two = {left, right, high};
  return leaf;
}

}  // namespace

Leaves fewer(const Scene& scene, const std::vector<std::uint32_t>& rows, const std::vector<std::int32_t>& pieceOf, const Materials& materials) {
  std::vector<std::size_t> start;
  for (std::size_t n = 0; n < rows.size(); n++) {
    bool follows = false;
    if (n && scene.kindOf[rows[n]] == scene.kindOf[rows[n - 1]]) for (const auto a : scene.triangles[rows[n]]) for (const auto b : scene.triangles[rows[n - 1]]) follows |= a == b;
    if (!follows) start.push_back(n);
  }
  const std::size_t many = start.size();
  start.push_back(rows.size());
  std::vector<OneLeaf> leaves(many);
  each(many, [&](std::size_t n) {
    std::vector<Tri> tri;
    for (std::size_t k = start[n]; k < start[n + 1]; k++) tri.push_back(scene.triangles[rows[k]]);
    leaves[n] = simpler(scene.points, tri);
    leaves[n].kind = scene.kindOf[rows[start[n]]]; leaves[n].piece = pieceOf[start[n]];
    leaves[n].whole = materials.all[static_cast<std::size_t>(leaves[n].kind)].petal;
  });
  std::vector<double> dice;
  Draws draws(5);
  for (std::size_t n = 0; n < many; n++) dice.push_back(draws.random());
  Leaves out;
  constexpr std::array<Spot, 3> SHARES = {{{1.0, 1.0}, {0.5, 1.4}, {0.25, 1.95}}};        // how many of them, how large
  for (std::size_t level = 0; level < SHARES.size(); level++) {
    auto& copy = out.copies[level];
    for (const bool second : {false, true}) for (std::size_t n = 0; n < many; n++) {
      const OneLeaf& leaf = leaves[n];
      if ((second && !leaf.both) || !(leaf.whole || dice[n] < SHARES[level][0])) continue;
      const Tri& tri = second ? leaf.two : leaf.one;
      copy.kind.push_back(leaf.kind); copy.piece.push_back(leaf.piece);
      if (!level) { copy.tri.push_back({-1 - tri[0], -1 - tri[1], -1 - tri[2]}); continue; }
      const double large = leaf.whole ? 1.0 : SHARES[level][1];
      const Row9& base = scene.points[static_cast<std::size_t>(leaf.one[0])];
      const auto from = static_cast<std::int32_t>(out.like.size());
      copy.tri.push_back({from, from + 1, from + 2});
      for (const auto p : tri) {
        const Row9& q = scene.points[static_cast<std::size_t>(p)];
        Flat3 at{};
        for (std::size_t c = 0; c < 3; c++) at[c] = static_cast<float>(static_cast<double>(base[c]) + static_cast<double>(q[c] - base[c]) * large);
        out.like.push_back(p); out.at.push_back(at);
      }
    }
  }
  return out;
}

}  // namespace maker
