#include "solids.h"

#include <cmath>
#include <string_view>

namespace maker {
namespace {

using Point = Flat3;
using Uv = std::array<float, 2>;
struct Side { std::vector<int> corner; std::vector<Uv> uv; };             // counterclockwise, seen from outside
struct Solid { std::vector<Point> at; std::vector<Side> sides; };

constexpr std::array<std::string_view, 54> ROUNDED = {
#include "rounded_box.inc"
};
constexpr double SHARP = 38;                      // degrees: from here on an edge is not shaded round

std::size_t axisOf(char side) { return static_cast<std::size_t>(side - 'x'); }

/** Its place in 3 rows of 4, turned about x, then y, then z. Blender keeps it in short numbers. */
struct Move {
  std::array<std::array<float, 4>, 3> m{};
  Move(const Triple& at, const Triple& turn) {
    const double a = radians(turn[0]), b = radians(turn[1]), c = radians(turn[2]);
    const double ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b), cc = std::cos(c), sc = std::sin(c);
    const std::array<Triple, 3> r = {{{cb * cc, sb * sa * cc - ca * sc, sb * ca * cc + sa * sc}, {cb * sc, sb * sa * sc + ca * cc, sb * ca * sc - sa * cc}, {-sb, cb * sa, cb * ca}}};
    for (std::size_t i = 0; i < 3; i++) { for (std::size_t k = 0; k < 3; k++) m[i][k] = static_cast<float>(r[i][k]); m[i][3] = static_cast<float>(at[i]); }
  }
  Point of(const Point& p) const {
    Point out{};
    for (std::size_t i = 0; i < 3; i++) out[i] = p[0] * m[i][0] + p[1] * m[i][1] + p[2] * m[i][2] + m[i][3];
    return out;
  }
};

/** Where on the texture a flat side lies: along the two axes it does not look along, the grain first. */
struct Texture {
  Point shift{};
  std::size_t along = 0;
  bool flow = false;
  Uv of(const Point& p, std::size_t axis) const {
    std::size_t a = axis == 0 ? 1 : 0, b = axis == 2 ? 1 : 2;
    if (along == b && !flow) std::swap(a, b);
    return {p[a] + shift[a], p[b] + shift[b]};
  }
};
Texture textureOf(const Piece& p, const Move& move) {
  Texture t;
  t.flow = p.flow;
  for (std::size_t n = 0; n < 3; n++) t.shift[n] = p.flow ? move.m[n][3] : static_cast<float>(p.shift[n]);
  if (p.along >= 0) t.along = static_cast<std::size_t>(p.along);
  else for (std::size_t n = 1; n < 3; n++) if (static_cast<float>(p.size[n]) > static_cast<float>(p.size[t.along])) t.along = n;
  return t;
}

/** Three points of a mesh as they are drawn, before the thing itself is put in its place. */
struct Shaped { std::array<int, 3> corner; std::array<Triple, 3> way; std::array<Uv, 3> uv; };
struct Mesh { std::vector<Point> at; std::vector<Shaped> tri; };

/** A box: its corners by number, 1 for the high x, 2 for y, 4 for z. */
Mesh plainBox(const Piece& p, const Move& move) {
  constexpr std::array<std::array<int, 4>, 6> SIDES = {{{0, 4, 6, 2}, {2, 6, 7, 3}, {3, 7, 5, 1}, {1, 5, 4, 0}, {2, 3, 1, 0}, {7, 6, 4, 5}}};
  constexpr std::array<int, 6> LOOKS = {-1, 2, 1, -2, -3, 3};             // along which axis, counted from 1
  const Texture texture = textureOf(p, move);
  std::array<Point, 8> own{};
  Mesh out;
  for (std::size_t n = 0; n < 8; n++) {
    for (std::size_t k = 0; k < 3; k++) own[n][k] = static_cast<float>(n >> k & 1 ? p.size[k] / 2 : -p.size[k] / 2);
    out.at.push_back(move.of(own[n]));
  }
  for (std::size_t s = 0; s < 6; s++) {
    const auto axis = static_cast<std::size_t>(std::abs(LOOKS[s]) - 1);
    Triple way{};
    for (std::size_t k = 0; k < 3; k++) way[k] = LOOKS[s] > 0 ? move.m[k][axis] : -move.m[k][axis];
    for (const auto& pick : {std::array<std::size_t, 3>{0, 1, 2}, std::array<std::size_t, 3>{0, 2, 3}}) {
      Shaped t{};
      for (std::size_t c = 0; c < 3; c++) {
        t.corner[c] = SIDES[s][pick[c]];
        t.way[c] = way;
        t.uv[c] = texture.of(own[static_cast<std::size_t>(t.corner[c])], axis);
      }
      out.tri.push_back(t);
    }
  }
  return out;
}

/** One with rounded edges. The ways its points look are the same for every size: worked out as Blender does, by the angle of each side there. */
Mesh roundedBox(const Piece& p, const Move& move) {
  constexpr double MID = 0.70710678118654752, FAR = 0.57735026918962576;   // how far round halfway along an edge, and in a corner
  constexpr Triple FLAT = {0.967292, 0.179369, 0.179369}, HALF = {0.919403, 0.359966, 0.158487}, CORNER = {0.888070, 0.325055, 0.325055};       // that way, to the other side, the rest
  const Texture texture = textureOf(p, move);
  std::array<Point, 56> own{};
  const auto number = [](char corner, char point) { return static_cast<std::size_t>(corner - '0') * 7 + (point == 'o' ? 6 : point >= 'x' ? static_cast<std::size_t>(point - 'x') : static_cast<std::size_t>(point - 'a') + 3); };
  const auto share = [](char point, std::size_t axis) {
    if (point >= 'x') return axis == axisOf(point) ? 1.0 : 0.0;
    if (point == 'o') return FAR;
    const auto off = static_cast<std::size_t>(point == 'a' ? 2 : point == 'b' ? 0 : 1);       // the axis it does not go round
    return axis == off ? 0.0 : MID;
  };
  Mesh out;
  out.at.resize(56);
  for (char corner = '0'; corner < '8'; corner++) for (const char point : {'x', 'y', 'z', 'a', 'b', 'c', 'o'}) {
    const auto n = number(corner, point);
    for (std::size_t k = 0; k < 3; k++) {
      const double far = p.size[k] / 2 - p.bevel + p.bevel * share(point, k);
      own[n][k] = static_cast<float>((corner - '0') >> k & 1 ? far : -far);
    }
    out.at[n] = move.of(own[n]);
  }
  for (const auto side : ROUNDED) {
    std::size_t axis = 0;
    for (std::size_t c = 1; c < 8; c += 2) if (side[c] >= 'x') axis = axisOf(side[c]);
    std::array<Triple, 4> ways{};
    for (std::size_t c = 0; c < 4; c++) {
      const char corner = side[2 * c], point = side[2 * c + 1];
      const Triple& how = point >= 'x' ? FLAT : point == 'o' ? CORNER : HALF;
      Triple way{};
      for (std::size_t k = 0; k < 3; k++) {
        const double much = k == axis ? how[0] : point < 'd' && share(point, k) > 0 ? how[1] : how[2];
        way[k] = (corner - '0') >> k & 1 ? much : -much;
      }
      for (std::size_t k = 0; k < 3; k++) ways[c][k] = move.m[k][0] * way[0] + move.m[k][1] * way[1] + move.m[k][2] * way[2];
    }
    for (const auto& pick : {std::array<std::size_t, 3>{0, 1, 2}, std::array<std::size_t, 3>{0, 2, 3}}) {
      Shaped t{};
      for (std::size_t c = 0; c < 3; c++) {
        const auto n = number(side[2 * pick[c]], side[2 * pick[c] + 1]);
        t.corner[c] = static_cast<int>(n); t.way[c] = ways[pick[c]]; t.uv[c] = texture.of(own[n], axis);
      }
      out.tri.push_back(t);
    }
  }
  return out;
}

Solid wedge(const Piece& p, const Move& move) {
  const double w = p.size[0] / 2, d = p.size[1] / 2, h = p.size[2] / 2;
  const std::array<Spot, 3> ends = {{{-w, -h}, {w, -h}, {p.form == Form::Falling ? -w : w, h}}};
  Solid out;
  for (const double y : {-d, d}) for (const auto& [x, z] : ends) out.at.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)});
  out.sides = {{{0, 1, 2}, {}}, {{5, 4, 3}, {}}};
  for (int n = 0; n < 3; n++) out.sides.push_back({{n, n + 3, (n + 1) % 3 + 3, (n + 1) % 3}, {}});
  const Texture texture = textureOf(p, move);
  for (auto& side : out.sides) {
    const auto at = [&](std::size_t n) { return wide(out.at[static_cast<std::size_t>(side.corner[n])].data()); };
    const Triple way = side.corner.size() == 3 ? cross(at(1) - at(0), at(2) - at(0)) : cross(at(0) - at(2), at(1) - at(3));
    std::size_t axis = 0;
    for (std::size_t n = 1; n < 3; n++) if (std::fabs(way[n]) > std::fabs(way[axis])) axis = n;
    for (const int c : side.corner) side.uv.push_back(texture.of(out.at[static_cast<std::size_t>(c)], axis));
  }
  return out;
}

/** Rings from bottom to top with sides between them, and a lid on both. */
Solid rod(const Piece& p) {
  const double radius = p.size[0] / 2, along = p.size[2], b = p.bevel, off = p.upright ? 0 : along / 2;
  const std::array<Spot, 4> profile = {{{radius - b, 0 - off}, {radius, b - off}, {p.top, along - b - off}, {p.top - b, along - off}}};
  const int sides = p.sides;
  Solid out;
  std::array<double, 4> run{};
  double most = 0;
  for (std::size_t i = 0; i < 4; i++) {
    const auto [r, z] = profile[i];
    most = std::max(most, r);
    if (i) run[i] = run[i - 1] + hypot(r - profile[i - 1][0], z - profile[i - 1][1]);
    for (int k = 0; k < sides; k++) out.at.push_back({static_cast<float>(r * std::cos(2 * PI * k / sides)), static_cast<float>(r * std::sin(2 * PI * k / sides)), static_cast<float>(z)});
  }
  const double round = 2 * PI * most;
  const auto uv = [&](int k, std::size_t i) { return Uv{static_cast<float>(static_cast<double>(k) / sides * round), static_cast<float>(run[i])}; };
  for (std::size_t i = 0; i < 3; i++) for (int k = 0; k < sides; k++) {
    const int low = static_cast<int>(i) * sides, n = (k + 1) % sides;
    out.sides.push_back({{low + k, low + n, low + sides + n, low + sides + k}, {uv(k, i), uv(k + 1, i), uv(k + 1, i + 1), uv(k, i + 1)}});
  }
  for (const bool top : {false, true}) {
    Side lid;
    for (int k = 0; k < sides; k++) lid.corner.push_back(top ? 3 * sides + k : sides - 1 - k);
    for (const int c : lid.corner) lid.uv.push_back({out.at[static_cast<std::size_t>(c)][0], out.at[static_cast<std::size_t>(c)][1]});
    out.sides.push_back(std::move(lid));
  }
  return out;
}

Triple unit(const Triple& a) { const double far = norm(a); return far > 0 ? a * (1 / far) : Triple{}; }

/** The way a whole side looks: straight up when it has no size at all, as in Blender. */
Triple wayOf(const std::vector<Point>& at, const Side& side) {
  const std::size_t many = side.corner.size();
  const auto spot = [&](std::size_t n) { return wide(at[static_cast<std::size_t>(side.corner[n % many])].data()); };
  Triple way{};
  if (many == 3) way = cross(spot(1) - spot(0), spot(2) - spot(0));
  else if (many == 4) way = cross(spot(0) - spot(2), spot(1) - spot(3));
  else for (std::size_t n = 1; n + 1 < many; n++) way = way + cross(spot(n) - spot(0), spot(n + 1) - spot(0));
  way = unit(way);
  return way == Triple{} ? Triple{0, 0, 1} : way;
}

/** Cuts a side in triangles: off goes every second corner, round after round. */
std::vector<std::array<std::size_t, 3>> cutUp(std::size_t many) {
  if (many == 3) return {{0, 1, 2}};
  if (many == 4) return {{0, 1, 2}, {0, 2, 3}};
  std::vector<std::array<std::size_t, 3>> out;
  std::vector<std::size_t> next(many), before(many);
  for (std::size_t n = 0; n < many; n++) { next[n] = (n + 1) % many; before[n] = (n + many - 1) % many; }
  std::size_t first = 0, ear = 0;
  for (std::size_t left = many; left > 3; left--) {
    const std::size_t p = before[ear], n = next[ear];
    out.push_back({p, ear, n});
    if (first == ear) first = n;
    next[p] = n; before[n] = p;
    ear = next[n];
  }
  out.push_back({first, next[first], next[next[first]]});
  return out;
}

/** Shades the corners of round things smoothly: at each point the sides that meet there without a sharp edge between them share one way, by how wide each is there. */
Mesh shaded(const Solid& from, const Move& move) {
  struct Corner { std::size_t side, at; int before, after; };
  Mesh out;
  for (const auto& p : from.at) out.at.push_back(move.of(p));
  std::vector<std::vector<Corner>> around(from.at.size());
  std::vector<Triple> ways;
  std::vector<std::vector<Triple>> looks;
  for (std::size_t s = 0; s < from.sides.size(); s++) {
    const auto& c = from.sides[s].corner;
    ways.push_back(wayOf(out.at, from.sides[s]));
    looks.emplace_back(c.size(), ways.back());
    for (std::size_t n = 0; n < c.size(); n++) around[static_cast<std::size_t>(c[n])].push_back({s, n, c[(n + c.size() - 1) % c.size()], c[(n + 1) % c.size()]});
  }
  const double sharp = std::cos(radians(SHARP));
  for (std::size_t v = 0; v < around.size(); v++) {
    const auto& here = around[v];
    Groups fans(here.size());
    for (std::size_t a = 0; a < here.size(); a++) for (std::size_t b = 0; b < here.size(); b++)
      if (here[a].after == here[b].before && dot(ways[here[a].side], ways[here[b].side]) >= sharp) fans.join(static_cast<std::uint32_t>(a), static_cast<std::uint32_t>(b));
    std::vector<Triple> all(here.size());
    std::vector<int> many(here.size());
    for (std::size_t a = 0; a < here.size(); a++) {
      const auto to = [&](int other) { return unit(wide(out.at[static_cast<std::size_t>(other)].data()) - wide(out.at[v].data())); };
      const auto fan = fans.top(static_cast<std::uint32_t>(a));
      all[fan] = all[fan] + ways[here[a].side] * std::acos(std::clamp(dot(to(here[a].before), to(here[a].after)), -1.0, 1.0));
      many[fan]++;
    }
    for (std::size_t a = 0; a < here.size(); a++) if (const auto fan = fans.top(static_cast<std::uint32_t>(a)); many[fan] > 1) looks[here[a].side][here[a].at] = unit(all[fan]);
  }
  for (std::size_t s = 0; s < from.sides.size(); s++) for (const auto& pick : cutUp(from.sides[s].corner.size())) {
    Shaped t{};
    for (std::size_t c = 0; c < 3; c++) { t.corner[c] = from.sides[s].corner[pick[c]]; t.way[c] = looks[s][pick[c]]; t.uv[c] = from.sides[s].uv[pick[c]]; }
    out.tri.push_back(t);
  }
  return out;
}

Mesh meshOf(const Piece& p) {
  const bool based = p.form != Form::Rod;         // a rod is drawn from where it stands, all else from its middle
  const Move move({p.at[0], p.at[1], based ? p.at[2] + p.size[2] / 2 : p.at[2]}, p.turn);
  if (p.form == Form::Slab) return p.bevel > 0 ? roundedBox(p, move) : plainBox(p, move);
  return shaded(p.form == Form::Rod ? rod(p) : wedge(p, move), move);
}

}  // namespace

void addSolids(Soup& to, const Drawn& drawn, const Place& where, const std::vector<std::int32_t>& slots, Shell shell) {
  std::array<double, 12> m{};
  for (std::size_t n = 0; n < 12; n++) m[n] = static_cast<float>(where[n]);
  // The way back, for the ways things look: turned the other way round, as a place never stretches.
  const std::array<Triple, 3> row = {{{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}}};
  for (const Piece& piece : drawn.pieces) {
    const Mesh mesh = meshOf(piece);
    for (const Shaped& t : mesh.tri) {
      std::array<Triple, 3> at{}, way{};
      for (std::size_t c = 0; c < 3; c++) {
        const Triple p = wide(mesh.at[static_cast<std::size_t>(t.corner[c])].data());
        Triple w{};
        for (std::size_t k = 0; k < 3; k++) { at[c][k] = dot(row[k], p) + m[4 * k + 3]; w[k] = dot(row[k], t.way[c]); }
        way[c] = w * (1 / (norm(w) + 1e-12));
      }
      // Narrow strips that curve are the rounded edges: that is where paint chips off.
      const double longest = std::max({norm(at[0] - at[2]), norm(at[1] - at[0]), norm(at[2] - at[1])}), area = norm(cross(at[1] - at[0], at[2] - at[0]));
      const bool curved = std::min({dot(way[0], way[1]), dot(way[1], way[2]), dot(way[2], way[0])}) < 0.97;
      const bool edge = area / std::max(longest, 1e-6) < 0.0035 && longest > 0.012 && curved;
      std::array<Soup::Corner, 3> out{};
      Tri number{};
      for (std::size_t c = 0; c < 3; c++) {
        for (std::size_t k = 0; k < 3; k++) { out[c][k] = static_cast<float>(at[c][k]); out[c][3 + k] = static_cast<float>(way[c][k]); }
        out[c][6] = t.uv[c][0]; out[c][7] = t.uv[c][1]; out[c][8] = edge ? 1.0f : 0.0f;
        number[c] = to.points + t.corner[c];
      }
      to.tri.push_back(out); to.point.push_back(number);
      to.slot.push_back(slots.at(static_cast<std::size_t>(piece.slot)));
      to.shell.push_back(shell);
    }
    to.points += static_cast<std::int32_t>(mesh.at.size());
  }
}

}  // namespace maker
