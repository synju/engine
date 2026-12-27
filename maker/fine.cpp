#include "fine.h"

#include <stdexcept>

namespace maker {
namespace {

const Value& in(const Value::Dict& from, const char* name) {
  const Value* found = find(from, name);
  if (!found) throw std::runtime_error(std::string("fine.json lacks ") + name);
  return *found;
}
std::string keyOf(const std::string& name, int variant, const Value::Dict& sizes) {
  std::string key = name + '|' + std::to_string(variant);
  for (const auto& [_, one] : sizes) { key += '|'; writeNumber(key, one.number()); }
  return key;
}
Triple three(const Value& from) { const auto& list = *from.list(); return {list.at(0).number(), list.at(1).number(), list.at(2).number()}; }

}  // namespace

Fine::Fine(const std::string& from, const Reading&)
    : folder(from), point(from + "/fine_point.npy"), tri(from + "/fine_tri.npy"), slot(from + "/fine_slot.npy"), spot(from + "/fine_spot.npy"), site(from + "/fine_site.npy"),
      probe(from + "/fine_probe.npy"), probeSlot(from + "/fine_probe_slot.npy"), face(from + "/fine_face.npy"), pictures(from + "/pictures.npy") {
  const auto points = point.rows<Row9>("<f4", ", 9)");
  const auto tris = tri.rows<Tri>("<i4", ", 3)");
  const auto slots = slot.rows<std::uint8_t>("|u1", ",)"), probeSlots = probeSlot.rows<std::uint8_t>("|u1", ",)");
  const auto spots = spot.rows<std::int32_t>("<i4", ",)"), sites = site.rows<std::int32_t>("<i4", ",)");
  const auto probes = probe.rows<Row7>("<f4", ", 7)"), faces = face.rows<Row7>("<f4", ", 7)");
  const Mapped file(from + "/fine.json"), names(from + "/parts.json");
  const Value about = readJson({file.data(), file.size()});
  if (!about.list()) throw std::runtime_error("fine.json is not as expected");
  for (const auto& one : *about.list()) {
    const auto& row = *one.dict();
    const auto part = [&](auto whole_, const char* name) {
      const auto& ends = *in(row, name).list();
      const auto a = static_cast<std::size_t>(ends.at(0).number()), b = static_cast<std::size_t>(ends.at(1).number());
      if (a > b || b > whole_.size()) throw std::runtime_error("the ready made items do not belong together");
      return whole_.subspan(a, b - a);
    };
    Whole made;
    made.name = *in(row, "name").text();
    made.variant = static_cast<int>(in(row, "variant").number());
    if (const Value* recipes = find(row, "materials")) for (const auto& text : *recipes->list()) made.materials.push_back(*text.text());
    if (const Value* words = find(row, "words")) made.words = *words->list();
    made.low = three(in(row, "low")); made.high = three(in(row, "high"));
    made.data = {part(points, "point"), part(tris, "tri"), part(slots, "slot"), part(probeSlots, "probe_slot"), part(spots, "spot"), part(sites, "site"), part(probes, "probe"), part(faces, "face")};
    number[keyOf(made.name, made.variant, *in(row, "sizes").dict())] = all.size();
    all.push_back(std::move(made));
  }
  const Value kept = readJson({names.data(), names.size()});
  for (const auto& name : *in(*kept.dict(), "pictures").list()) pictureOf.emplace(*name.text(), pictureOf.size());
}

const Whole& Fine::of(const std::string& name, int variant, const Value::Dict& sizes) const {
  const auto key = keyOf(name, variant, sizes);
  const auto found = number.find(key);
  if (found == number.end()) throw std::runtime_error("not ready made in full detail: " + key);
  return all[found->second];
}

std::span<const unsigned char> Fine::picture(const std::string& name) const {
  using Small = std::array<unsigned char, 512 * 512 * 3>;
  const auto found = pictureOf.find(name);
  if (found == pictureOf.end()) return {};
  const auto rows = pictures.rows<Small>("|u1", ", 512, 512, 3)");
  if (found->second >= rows.size()) throw std::runtime_error("pictures.npy lacks " + name);
  return rows[found->second];
}

}  // namespace maker
