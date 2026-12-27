// Sums that come out as in Python, to the last digit. Where C++ rounds differently, a room would slowly become another one.
#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace maker {

using Spot = std::array<double, 2>;               // x, y
using Box = std::array<double, 4>;                // from x, y to x, y
using Block = std::array<double, 6>;              // from x, y, z to x, y, z
using Place = std::array<double, 12>;             // 3 rows of 4: where a thing is and how it is turned
using Triple = std::array<double, 3>;

constexpr double PI = 3.14159265358979323846;

inline double radians(double x) { return x * (PI / 180.0); }
inline double degrees(double x) { return x * (180.0 / PI); }

/** Rounds half to even, as round(x) does. */
inline long whole(double x) { return std::lrint(x); }

/** round(x, digits): by the digits it really has, not by multiplying. */
inline double rounded(double x, int digits) {
  char text[400];
  const auto end = std::to_chars(text, text + sizeof text, x, std::chars_format::fixed, digits).ptr;
  double out = 0;
  std::from_chars(text, end, out);
  return out;
}

/** x % y with the sign of y. */
inline double rest(double x, double y) {
  double m = std::fmod(x, y);
  if (m != 0) { if ((y < 0) != (m < 0)) m += y; } else m = std::copysign(0.0, y);
  return m;
}

/** The length of an arrow, as math.hypot and math.dist work it out: more exact than the one of C. */
template <std::size_t N> double length(std::array<double, N> v) {
  double most = 0;
  for (double& x : v) { x = std::fabs(x); most = std::max(most, x); }
  if (most == 0 || !std::isfinite(most)) return most;
  int e = 0;
  std::frexp(most, &e);
  if (e < -1023) return most;                     // far below anything in a room
  const double scale = std::ldexp(1.0, -e);
  double all = 1.0, one = 0.0, two = 0.0;
  const auto add = [&](double x, double y) {
    const double high = x * y, low = std::fma(x, y, -high), sum = all + high;
    two += (all - sum) + high;
    all = sum;
    one += low;
  };
  for (double x : v) { x *= scale; add(x, x); }
  double h = std::sqrt(all - 1.0 + (one + two));
  add(-h, h);
  h += (all - 1.0 + (one + two)) / (2.0 * h);
  return h / scale;
}
inline double hypot(double x, double y) { return length<2>({x, y}); }
inline double dist(const Spot& a, const Spot& b) { return length<2>({a[0] - b[0], a[1] - b[1]}); }
inline double dist(const Triple& a, const Triple& b) { return length<3>({a[0] - b[0], a[1] - b[1], a[2] - b[2]}); }

/** sum() of numbers with a point: it keeps what rounding loses. */
class Sum {
public:
  void add(double x) {
    const double t = high + x;
    low += std::fabs(high) >= std::fabs(x) ? (high - t) + x : (x - t) + high;
    high = t;
  }
  double all() const { return low != 0 && std::isfinite(low) ? high + low : high; }
private:
  double high = 0, low = 0;
};
template <class Many, class Of> double sum(const Many& many, Of of) { Sum s; for (const auto& one : many) s.add(of(one)); return s.all(); }

/** sorted() keeps equal ones in their order. */
template <class T> std::vector<T> sorted(std::vector<T> v) { std::stable_sort(v.begin(), v.end()); return v; }
/** sorted({...}): of equal ones the first stays. */
inline std::vector<double> sortedSet(const std::vector<double>& v) {
  std::vector<double> out;
  for (double x : v) if (std::find(out.begin(), out.end(), x) == out.end()) out.push_back(x);
  return sorted(out);
}
template <class T> void append(std::vector<T>& to, const std::vector<T>& more) { to.insert(to.end(), more.begin(), more.end()); }

/** The one for which of() gives the least; the first of equal ones. */
template <class T, class Of> const T& least(const std::vector<T>& v, Of of) {
  if (v.empty()) throw std::runtime_error("nothing to choose from");
  std::size_t best = 0;
  auto low = of(v[0]);
  for (std::size_t n = 1; n < v.size(); n++) if (auto got = of(v[n]); got < low) { low = got; best = n; }
  return v[best];
}

}  // namespace maker
