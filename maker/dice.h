// The dice of Python's random.Random: the same words give the same throws, in the same order.
#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <vector>

#include "sums.h"

namespace maker {

class Dice {
public:
  explicit Dice(std::string_view words);          // random.Random("...")

  double random();                                // 0 up to 1
  std::uint64_t bits(int many);                   // at most 64
  double uniform(double a, double b) { return a + (b - a) * random(); }
  double gauss(double middle, double wide);
  std::size_t below(std::size_t n);
  int range(int n) { return static_cast<int>(below(static_cast<std::size_t>(n))); }
  int range(int from, int to) { return from + range(to - from); }

  template <class T> T choice(const std::vector<T>& from) {
    if (from.empty()) throw std::runtime_error("nothing to choose from");
    return from[below(from.size())];
  }
  template <class T> T choice(std::initializer_list<T> from) { return from.begin()[below(from.size())]; }
  template <class T, std::size_t N> const T& choice(const std::array<T, N>& from) { return from[below(N)]; }

  /** Which one, when some come more often. */
  int weighted(const std::vector<double>& often);
  template <class T> T choices(std::initializer_list<T> from, const std::vector<double>& often) { return from.begin()[weighted(often)]; }

  template <class T> void shuffle(std::vector<T>& v) {
    for (std::size_t i = v.size(); i-- > 1;) std::swap(v[i], v[below(i + 1)]);
  }
  template <class T> std::vector<T> sample(std::vector<T> from, std::size_t many) {
    if (many > from.size()) throw std::runtime_error("more wanted than there are");
    if (from.size() > 21) throw std::runtime_error("sample is only made for a few");      // Python goes another way then, nobody needs it here
    std::vector<T> out;
    for (std::size_t i = 0; i < many; i++) {
      const std::size_t left = from.size() - i, j = below(left);
      out.push_back(from[j]);
      from[j] = from[left - 1];
    }
    return out;
  }

  /** All there is to know, to go on somewhere else: as in random.Random.setstate. */
  const std::array<std::uint32_t, 624>& words() const { return state; }
  int at() const { return next; }
  const std::optional<double>& kept() const { return spare; }

private:
  std::uint32_t word();
  std::array<std::uint32_t, 624> state{};
  int next = 624;
  std::optional<double> spare;                    // gauss makes two at once
};

}  // namespace maker
