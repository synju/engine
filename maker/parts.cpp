#include "parts.h"

#include "fitting.h"

namespace maker {
namespace {

std::string keyOf(const std::string& name, int variant, const Value::Dict& sizes) {
  std::string key = name + '|' + std::to_string(variant);
  for (const auto& [_, one] : sizes) { key += '|'; writeNumber(key, one.number()); }
  return key;
}

const Value& in(const Value::Dict& from, const char* name) {
  const Value* found = find(from, name);
  if (!found) throw std::runtime_error(std::string("the ready made items lack ") + name);
  return *found;
}
template <std::size_t N> std::array<double, N> numbers(const Value& from) {
  std::array<double, N> out{};
  if (!from.list() || from.list()->size() != N) throw std::runtime_error("not as many numbers as expected");
  for (std::size_t n = 0; n < N; n++) out[n] = (*from.list())[n].number();
  return out;
}
const Value::Dict& dictOf(const Value& from) { if (!from.dict()) throw std::runtime_error("the ready made items are not as expected"); return *from.dict(); }
const Value::List& listOf(const Value& from) { if (!from.list()) throw std::runtime_error("the ready made items are not as expected"); return *from.list(); }

}  // namespace

Parts::Parts(const std::string& folder, const Reading&) : tri(folder + "/tri.npy"), node(folder + "/node.npy") {
  const Mapped file(folder + "/parts.json");
  const Value all = readJson({file.data(), file.size()});
  const auto& about = dictOf(all);
  const auto corners = tri.rows<std::array<float, 9>>("<f4", ", 9)");
  const auto boxes = node.rows<std::array<float, 8>>("<f4", ", 8)");
  const std::size_t tris = corners.size(), nodes = boxes.size();
  for (const auto& [name, many] : dictOf(in(about, "counts"))) counts[name] = static_cast<int>(many.number());
  for (const auto& [family, some] : dictOf(in(about, "prints"))) {
    labels.emplace_back(family, std::vector<std::pair<std::string, bool>>{});
    for (const auto& [name, drawn] : dictOf(some)) labels.back().second.emplace_back(name, drawn.yes());
  }
  const auto& list = listOf(in(about, "parts"));
  parts.reserve(list.size());                     // fast.c keeps pointing at their numbers
  for (const auto& one : list) {
    const auto& from = dictOf(one);
    Part p;
    p.name = *in(from, "name").text();
    p.variant = static_cast<int>(in(from, "variant").number());
    p.sizes = dictOf(in(from, "sizes"));
    p.low = numbers<3>(in(from, "low")); p.high = numbers<3>(in(from, "high")); p.foot = numbers<4>(in(from, "foot"));
    for (const auto& level : listOf(in(from, "levels"))) for (const double x : numbers<7>(level)) p.levels.push_back(x);
    for (const auto& made : listOf(in(from, "materials"))) p.materials.push_back(*made.text());
    const auto first = static_cast<std::size_t>(in(from, "first").number()), many = static_cast<std::size_t>(in(from, "count").number()), tree = static_cast<std::size_t>(in(from, "node").number());
    if (first + many > tris || tree >= nodes) throw std::runtime_error("the ready made items do not belong together");
    parts.push_back(std::move(p));
    Part& kept = parts.back();
    kept.shape = add_shape(corners[first].data(), boxes[tree].data(), kept.low.data(), kept.high.data(), kept.foot.data(), kept.levels.data(), static_cast<int>(kept.levels.size() / 7));
    number[keyOf(kept.name, kept.variant, kept.sizes)] = parts.size() - 1;
  }
}

int Parts::count(const std::string& name) const {
  const auto found = counts.find(name);
  if (found == counts.end()) throw std::runtime_error("no such thing: " + name);
  return found->second;
}

const Part& Parts::of(const std::string& name, int variant, const Value::Dict& sizes) const {
  const auto key = keyOf(name, variant, sizes);
  const auto found = number.find(key);
  if (found == number.end()) throw std::runtime_error("not ready made: " + key);
  return parts[found->second];
}

}  // namespace maker
