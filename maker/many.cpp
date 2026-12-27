#include "many.h"

#include <stdexcept>

namespace maker {

double pairwise(const double* a, std::size_t many, std::size_t step) {
  if (many < 8) { double s = many ? a[0] : 0; for (std::size_t n = 1; n < many; n++) s += a[n * step]; return s; }
  if (many <= 128) {
    std::array<double, 8> r{};
    for (std::size_t k = 0; k < 8; k++) r[k] = a[k * step];
    std::size_t n = 8;
    for (; n + 8 <= many; n += 8) for (std::size_t k = 0; k < 8; k++) r[k] += a[(n + k) * step];
    double s = ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
    for (; n < many; n++) s += a[n * step];
    return s;
  }
  std::size_t half = many / 2;
  half -= half % 8;
  return pairwise(a, half, step) + pairwise(a + half * step, many - half, step);
}

void sortKeyed(std::vector<Keyed>& all) {
  const auto before = [](const Keyed& a, const Keyed& b) { return a.key != b.key ? a.key < b.key : a.at < b.at; };
  constexpr std::size_t PARTS = 16;
  if (all.size() < 50000) { std::sort(all.begin(), all.end(), before); return; }
  const auto from = [&](std::size_t n) { return all.begin() + static_cast<std::ptrdiff_t>(all.size() * std::min(n, PARTS) / PARTS); };
  eachLong(PARTS, [&](std::size_t n) { std::sort(from(n), from(n + 1), before); });
  for (std::size_t w = 1; w < PARTS; w *= 2) eachLong(PARTS / (2 * w), [&](std::size_t n) { std::inplace_merge(from(2 * w * n), from(2 * w * n + w), from(2 * w * (n + 1)), before); });
}

Welded weld(std::vector<Keyed> keys) {
  sortKeyed(keys);
  Welded out;
  out.back.resize(keys.size());
  for (std::size_t n = 0; n < keys.size(); n++) {
    if (!n || keys[n].key != keys[n - 1].key) out.first.push_back(keys[n].at);
    out.back[keys[n].at] = static_cast<std::int32_t>(out.first.size()) - 1;
  }
  return out;
}

Draws::Draws(int seed) {                          // what numpy makes of those seeds
  const auto whole_ = [](std::uint64_t high, std::uint64_t low) { return static_cast<Huge>(high) << 64 | low; };
  if (seed == 1) { state = whole_(0x9c5b484bfedb756c, 0x2a6e7d6f320fbc7e); step = whole_(0x922af2da2645f895, 0xa19857b95740937b); }
  else if (seed == 5) { state = whole_(0xe500c1d129ce9183, 0xd973b921e554efee); step = whole_(0xaf6f7b8c936ab4a4, 0x4f020b7b2d10234d); }
  else throw std::runtime_error("no such dice");
}
double Draws::random() {
  constexpr std::uint64_t HIGH = 2549297995355413924ULL, LOW = 4865540595714422341ULL;
  state = state * (static_cast<Huge>(HIGH) << 64 | LOW) + step;
  const auto x = static_cast<std::uint64_t>(state >> 64) ^ static_cast<std::uint64_t>(state);
  const auto turn = static_cast<unsigned>(state >> 122);
  return static_cast<double>((x >> turn | x << ((64 - turn) & 63)) >> 11) * (1.0 / 9007199254740992.0);
}

}  // namespace maker
