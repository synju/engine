#include "dice.h"

#include <bit>
#include <cmath>

namespace maker {
namespace {

#include "sha512.inc"

std::vector<std::uint8_t> sha512(std::vector<std::uint8_t> text) {
  const std::uint64_t many = text.size() * 8;
  text.push_back(0x80);
  while (text.size() % 128 != 112) text.push_back(0);
  text.insert(text.end(), 8, 0);                                           // its length takes 16 bytes, of which 8 are nought
  for (int k = 7; k >= 0; k--) text.push_back(static_cast<std::uint8_t>(many >> (8 * k)));
  std::array<std::uint64_t, 8> h;
  std::copy(std::begin(START), std::end(START), h.begin());
  for (std::size_t from = 0; from < text.size(); from += 128) {
    std::array<std::uint64_t, 80> w{};
    for (std::size_t i = 0; i < 128; i++) w[i / 8] = w[i / 8] << 8 | text[from + i];
    for (std::size_t i = 16; i < 80; i++) {
      const std::uint64_t a = w[i - 15], b = w[i - 2];
      w[i] = w[i - 16] + (std::rotr(a, 1) ^ std::rotr(a, 8) ^ a >> 7) + w[i - 7] + (std::rotr(b, 19) ^ std::rotr(b, 61) ^ b >> 6);
    }
    auto v = h;
    for (std::size_t i = 0; i < 80; i++) {
      const std::uint64_t one = v[7] + (std::rotr(v[4], 14) ^ std::rotr(v[4], 18) ^ std::rotr(v[4], 41)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + EACH[i] + w[i];
      const std::uint64_t two = (std::rotr(v[0], 28) ^ std::rotr(v[0], 34) ^ std::rotr(v[0], 39)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
      v = {one + two, v[0], v[1], v[2], v[3] + one, v[4], v[5], v[6]};
    }
    for (std::size_t i = 0; i < 8; i++) h[i] += v[i];
  }
  std::vector<std::uint8_t> out;
  for (const std::uint64_t x : h) for (int k = 7; k >= 0; k--) out.push_back(static_cast<std::uint8_t>(x >> (8 * k)));
  return out;
}

}  // namespace

Dice::Dice(std::string_view words) {
  // The words and their hash are one long number, which is cut into pieces from its low end.
  std::vector<std::uint8_t> text(words.begin(), words.end());
  const auto hash = sha512(text);
  text.insert(text.end(), hash.begin(), hash.end());
  std::vector<std::uint32_t> key;
  for (std::size_t n = 0; n < text.size(); n++) {
    if (n % 4 == 0) key.push_back(0);
    key.back() |= static_cast<std::uint32_t>(text[text.size() - 1 - n]) << (8 * (n % 4));
  }
  while (key.size() > 1 && !key.back()) key.pop_back();

  constexpr std::size_t N = 624;
  state[0] = 19650218;
  for (std::size_t i = 1; i < N; i++) state[i] = 1812433253U * (state[i - 1] ^ state[i - 1] >> 30) + static_cast<std::uint32_t>(i);
  std::size_t i = 1, j = 0;
  for (std::size_t k = std::max(N, key.size()); k; k--) {
    state[i] = (state[i] ^ (state[i - 1] ^ state[i - 1] >> 30) * 1664525U) + key[j] + static_cast<std::uint32_t>(j);
    if (++i >= N) { state[0] = state[N - 1]; i = 1; }
    if (++j >= key.size()) j = 0;
  }
  for (std::size_t k = N - 1; k; k--) {
    state[i] = (state[i] ^ (state[i - 1] ^ state[i - 1] >> 30) * 1566083941U) - static_cast<std::uint32_t>(i);
    if (++i >= N) { state[0] = state[N - 1]; i = 1; }
  }
  state[0] = 0x80000000U;
}

std::uint32_t Dice::word() {
  if (next >= 624) {
    for (std::size_t k = 0; k < 624; k++) {
      const std::uint32_t y = (state[k] & 0x80000000U) | (state[(k + 1) % 624] & 0x7fffffffU);
      state[k] = state[(k + 397) % 624] ^ y >> 1 ^ (y & 1 ? 0x9908b0dfU : 0);
    }
    next = 0;
  }
  std::uint32_t y = state[static_cast<std::size_t>(next++)];
  y ^= y >> 11;
  y ^= y << 7 & 0x9d2c5680U;
  y ^= y << 15 & 0xefc60000U;
  return y ^ y >> 18;
}

double Dice::random() {
  const std::uint32_t a = word() >> 5, b = word() >> 6;
  return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
}

std::uint64_t Dice::bits(int many) {
  if (many <= 0) return 0;
  if (many <= 32) return word() >> (32 - many);
  const std::uint64_t low = word();
  return low | static_cast<std::uint64_t>(word() >> (64 - many)) << 32;
}

std::size_t Dice::below(std::size_t n) {
  if (!n) throw std::runtime_error("nothing to choose from");
  const int many = std::bit_width(n);
  std::uint64_t r = bits(many);
  while (r >= n) r = bits(many);
  return r;
}

int Dice::weighted(const std::vector<double>& often) {
  std::vector<double> until;
  double all = 0;
  for (std::size_t n = 0; n < often.size(); n++) until.push_back(all = n ? all + often[n] : often[n]);
  const double at = random() * all;
  return static_cast<int>(std::upper_bound(until.begin(), until.end() - 1, at) - until.begin());
}

double Dice::gauss(double middle, double wide) {
  double z;
  if (spare) { z = *spare; spare.reset(); }
  else {
    const double a = random() * (2 * PI), far = std::sqrt(-2.0 * std::log(1.0 - random()));
    z = std::cos(a) * far;
    spare = std::sin(a) * far;
  }
  return middle + z * wide;
}

}  // namespace maker
