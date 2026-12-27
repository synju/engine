// For long rows of numbers: work on several threads, and sums, sorting and dice that come out as those of numpy.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <span>
#include <utility>
#include <vector>

#include "sums.h"

namespace maker {

using Flat3 = std::array<float, 3>;
using Tri = std::array<std::int32_t, 3>;

inline Triple operator+(const Triple& a, const Triple& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
inline Triple operator-(const Triple& a, const Triple& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline Triple operator*(const Triple& a, double b) { return {a[0] * b, a[1] * b, a[2] * b}; }
inline double dot(const Triple& a, const Triple& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline Triple cross(const Triple& a, const Triple& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
inline double norm(const Triple& a) { return std::sqrt(dot(a, a)); }
inline Triple wide(const float* a) { return {a[0], a[1], a[2]}; }

/** Nothing that goes wrong may leave a thread: it is kept here and told afterwards. */
class Trouble {
public:
  template <class Does> void watch(Does does) {
    try { does(); } catch (...) {
#pragma omp critical(maker_trouble)
      if (!what) what = std::current_exception();
    }
  }
  void tell() const { if (what) std::rethrow_exception(what); }
private:
  std::exception_ptr what;
};
/** does(n) for each n below many, on several threads at once: so each must keep to its own. */
template <class Does> void each(std::size_t many, Does does) {
  constexpr std::size_t LOT = 4096;
  const std::size_t lots = (many + LOT - 1) / LOT;
  Trouble trouble;
#pragma omp parallel for schedule(static) if (lots > 1)
  for (std::size_t lot = 0; lot < lots; lot++) trouble.watch([&] { for (std::size_t n = lot * LOT; n < std::min(many, (lot + 1) * LOT); n++) does(n); });
  trouble.tell();
}
/** The same for a few that take long, and not all as long. */
template <class Does> void eachLong(std::size_t many, Does does) {
  Trouble trouble;
#pragma omp parallel for schedule(dynamic, 1)
  for (std::size_t n = 0; n < many; n++) trouble.watch([&] { does(n); });
  trouble.tell();
}

/** a.sum() of numpy: in halves, so that less is lost to rounding. */
double pairwise(const double* a, std::size_t many, std::size_t step = 1);
inline double pairwise(const std::vector<double>& a) { return pairwise(a.data(), a.size()); }

/** What was given a key, sorted by it; those with the same key stay in their order. */
struct Keyed { std::uint64_t key; std::uint32_t at; };
void sortKeyed(std::vector<Keyed>& all);

/** np.lexsort and argsort(kind="stable"): the order of so many rows when before(a, b) says which of two is first. */
template <class Before> std::vector<std::uint32_t> ordered(std::size_t many, Before before) {
  std::vector<std::uint32_t> out(many);
  for (std::size_t n = 0; n < many; n++) out[n] = static_cast<std::uint32_t>(n);
  std::stable_sort(out.begin(), out.end(), before);
  return out;
}

/** One key for a row of whole numbers, as in weld of fine.py: the order of the points comes from it, so it must be this one. */
class Hash {
public:
  void add(double x) {
    constexpr std::array<std::uint64_t, 10> ODD = {0x41835ef9bc91727f, 0x79a8cb5de0a95433, 0x1273d27b04760c67, 0x796d5857695637e9, 0x27ea17d01fe6b955,
      0x362f8fa2ef3c3825, 0x69f22899a2f73693, 0x3460a32620e51d65, 0x465916015268fd15, 0x3870e990af98131};
    key = (key ^ (static_cast<std::uint64_t>(static_cast<std::int64_t>(std::nearbyint(x))) * ODD[n++])) * 0x9E3779B97F4A7C15ULL;
    key ^= key >> 29;
  }
  std::uint64_t key = 0;
private:
  std::size_t n = 0;
};
/** Which rows are the same: where one of each is, and for every row the number of its kind. */
struct Welded { std::vector<std::uint32_t> first; std::vector<std::int32_t> back; };
Welded weld(std::vector<Keyed> keys);
template <class Of> Welded weld(std::size_t many, Of of) {
  std::vector<Keyed> keys(many);
  each(many, [&](std::size_t n) { Hash h; of(n, h); keys[n] = {h.key, static_cast<std::uint32_t>(n)}; });
  return weld(std::move(keys));
}

/** The dice of np.random.default_rng, as far as they are used: seeds 1 and 5. */
class Draws {
public:
  explicit Draws(int seed);
  double random();
private:
  __extension__ using Huge = unsigned __int128;
  Huge state, step;
};

/** Things that belong together get the least number among them. */
class Groups {
public:
  explicit Groups(std::size_t many) : up(many) { for (std::size_t n = 0; n < many; n++) up[n] = static_cast<std::uint32_t>(n); }
  std::uint32_t top(std::uint32_t n) { while (up[n] != n) { up[n] = up[up[n]]; n = up[n]; } return n; }
  void join(std::uint32_t a, std::uint32_t b) { a = top(a); b = top(b); if (a < b) up[b] = a; else up[a] = b; }
private:
  std::vector<std::uint32_t> up;
};

}  // namespace maker
