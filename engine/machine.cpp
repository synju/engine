#include "engine/machine.h"

#include <simdjson.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

namespace engine {

namespace {

const std::map<std::string, Machine::Kind, std::less<>> KINDS{{"coat", Machine::Kind::Coat}, {"metal", Machine::Kind::Metal}, {"dark", Machine::Kind::Dark}, {"rubber", Machine::Kind::Rubber}, {"plain", Machine::Kind::Plain},
  {"glow", Machine::Kind::Glow}, {"shiny", Machine::Kind::Shiny}, {"screen", Machine::Kind::Screen}, {"glass", Machine::Kind::Glass}};
constexpr float LOOK = 0.3f;                      // seconds between looks for changed files

using Element = simdjson::dom::element;

float number(const Element& of, const char* name, float usual = 0) { double found = 0; return of[name].get(found) == simdjson::SUCCESS ? static_cast<float>(found) : usual; }
bool yes(const Element& of, const char* name) { bool found = false; return of[name].get(found) == simdjson::SUCCESS && found; }
Vec3 three(const Element& of, const char* name) {
  simdjson::dom::array found;
  if (of[name].get(found) != simdjson::SUCCESS || found.size() != 3) return {};
  return {static_cast<float>(double(found.at(0))), static_cast<float>(double(found.at(1))), static_cast<float>(double(found.at(2)))};
}
std::array<float, 2> two(const Element& of, const char* name) { return {static_cast<float>(double(of[name].at(0))), static_cast<float>(double(of[name].at(1)))}; }

std::string textOf(const Element& of, const char* name) { std::string_view found; return of[name].get(found) == simdjson::SUCCESS ? std::string(found) : std::string(); }
Vec3 across(const Mat4& m, Vec3 p, float w) { return {m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12] * w, m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13] * w, m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14] * w}; }
/** Back again: it only turns and moves, so its turn undoes itself when read the other way. */
Vec3 back(const Mat4& m, Vec3 p, float w) {
  p = p - Vec3{m.m[12], m.m[13], m.m[14]} * w;
  return {m.m[0] * p.x + m.m[1] * p.y + m.m[2] * p.z, m.m[4] * p.x + m.m[5] * p.y + m.m[6] * p.z, m.m[8] * p.x + m.m[9] * p.y + m.m[10] * p.z};
}

Mat4 jointed(Vec3 at, Vec3 by) {
  const float a = std::cos(by.x), b = std::sin(by.x), c = std::cos(by.y), d = std::sin(by.y), e = std::cos(by.z), f = std::sin(by.z);
  Mat4 out;                                       // first round x, then y, then z
  out.m = {c * e, c * f, -d, 0, b * d * e - a * f, b * d * f + a * e, b * c, 0, a * d * e + b * f, a * d * f - b * e, a * c, 0, at.x, at.y, at.z, 1};
  return out;
}

/** Whether a line passes through a box at all. */
bool through(const Box& box, Vec3 from, Vec3 way) {
  float first = 0, last = std::numeric_limits<float>::max();
  const float at[] = {from.x, from.y, from.z}, to[] = {way.x, way.y, way.z}, low[] = {box.low.x, box.low.y, box.low.z}, high[] = {box.high.x, box.high.y, box.high.z};
  for (int k = 0; k < 3; k++) {
    if (std::abs(to[k]) < 1e-9f) { if (at[k] < low[k] || at[k] > high[k]) return false; continue; }
    const float a = (low[k] - at[k]) / to[k], b = (high[k] - at[k]) / to[k];
    first = std::max(first, std::min(a, b)); last = std::min(last, std::max(a, b));
  }
  return first <= last;
}

Vec3 placeOf(const Corner& one) { return {one.x, one.y, one.z}; }

}  // namespace

Machine::Machine(Window& window_, const std::string& folder_) : window(window_), folder(folder_) {
  if (filesIn(folder, ".part").empty()) throw std::runtime_error("There are no parts in " + folder);
  update(LOOK);
}

Machine::Read Machine::read(const std::string& path) {
  const std::vector<std::uint8_t> bytes = File(path).all();
  std::uint32_t words = 0;
  if (bytes.size() < 8 || std::memcmp(bytes.data(), "PART", 4) != 0) throw std::runtime_error(path + " is no part");
  std::memcpy(&words, bytes.data() + 4, 4);
  if (bytes.size() < 8 + std::size_t{words}) throw std::runtime_error(path + " ends too soon");
  simdjson::dom::parser parser;
  const Element about = parser.parse(reinterpret_cast<const char*>(bytes.data()) + 8, words);

  Read out;
  Section& section = out.section;
  std::size_t at = 8 + std::size_t{words};
  const auto next = [&](void* into, std::size_t many) {
    if (at + many > bytes.size()) throw std::runtime_error(path + " ends too soon");
    if (many) std::memcpy(into, bytes.data() + at, many);
    at += many;
  };
  section.corners.resize(std::uint64_t(about["corners"])); next(section.corners.data(), section.corners.size() * sizeof(Corner));
  section.triangles.resize(std::uint64_t(about["numbers"])); next(section.triangles.data(), section.triangles.size() * sizeof(std::uint32_t));
  for (const std::uint32_t one : section.triangles) if (one >= section.corners.size()) throw std::runtime_error(path + " asks for corners it does not have");

  std::map<std::string, int, std::less<>> numbers;
  for (const auto& [name, one] : about["bones"].get_object()) {
    numbers.emplace(std::string(name), static_cast<int>(out.bones.size()));
    Bone& bone = out.bones.emplace_back(); bone.name = name; bone.at = three(one, "at");
    out.parents.emplace_back(std::string_view(one["parent"])); out.geared.emplace_back(); out.ends.emplace_back();
  }
  for (const auto& [name, one] : about["gears"].get_object()) {
    const auto k = static_cast<std::size_t>(numbers.at(std::string(name)));
    out.geared[k] = std::string_view(one["of"]); out.bones[k].times = number(one, "times");
  }
  if (simdjson::dom::object cables; about["cables"].get(cables) == simdjson::SUCCESS) for (const auto& [name, one] : cables) {
    const auto k = static_cast<std::size_t>(numbers.at(std::string(name)));
    Bone& bone = out.bones[k];
    out.ends[k] = std::string_view(one["to"]); bone.a = three(one, "a"); bone.b = three(one, "b"); bone.bow = three(one, "bow"); bone.longness = number(one, "long");
    if (one["into"].error() == simdjson::SUCCESS) bone.into = three(one, "into");
  }
  if (simdjson::dom::array joints; about["joints"].get(joints) == simdjson::SUCCESS) for (const Element one : joints)
    section.joints.push_back({std::string(std::string_view(one["bone"])), std::string_view(one["axis"]).at(0), number(one, "least"), number(one, "most"), textOf(one, "group"), textOf(one, "name")});
  for (const Element one : about["looks"]) {
    const auto kind = KINDS.find(std::string_view(one["kind"]));
    const Kind known = kind == KINDS.end() ? Kind::Plain : kind->second;       // something newer than this engine: better plain than not there
    section.matters.push_back({known == Kind::Plain && yes(one, "grain") ? Kind::Plastic : known, three(one, "tone"), three(one, "edge"), number(one, "rough", 0.5f), number(one, "wear"), number(one, "seed"), number(one, "glow"), yes(one, "brushed"), yes(one, "broad")});
  }
  if (simdjson::dom::array pieces; about["pieces"].get(pieces) == simdjson::SUCCESS) for (const Element one : pieces) section.pieces.push_back({std::string(std::string_view(one.at(0))), std::string(std::string_view(one.at(1)))});
  // What has no name of its own goes by that of its file.
  const std::size_t from = path.find_last_of('/') + 1, named = section.pieces.size();
  std::string file = path.substr(from, path.find_last_of('.') - from);
  if (!file.empty()) file[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(file[0])));
  section.pieces.push_back({"Parts", file});
  for (const Element one : about["groups"]) {
    Group group{numbers.at(std::string(std::string_view(one["bone"]))), std::uint64_t(one["look"]), static_cast<std::uint32_t>(std::uint64_t(one["first"])), static_cast<std::uint32_t>(std::uint64_t(one["many"])), {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}}};
    if (group.matter >= section.matters.size() || std::size_t{group.first} + group.many > section.triangles.size()) throw std::runtime_error(path + " asks for more than it has");
    for (std::uint32_t k = group.first; k < group.first + group.many; k++) {
      const Vec3 p = placeOf(section.corners[section.triangles[k]]); Vec3 &low = group.box.low, &high = group.box.high;
      low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}; high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    const float piece = number(one, "piece", -1);
    group.piece = piece >= 0 && piece < static_cast<float>(named) ? static_cast<std::size_t>(piece) : named;
    section.groups.push_back(group);
  }
  for (const Element one : about["screens"]) {
    Screen& screen = section.screens.emplace_back();
    screen.matter = std::uint64_t(one["look"]); screen.wide = static_cast<int>(std::int64_t(one["wide"])); screen.high = static_cast<int>(std::int64_t(one["high"])); screen.frames = static_cast<int>(std::int64_t(one["frames"]));
    screen.rate = number(one, "rate", 8); screen.at = two(one, "at"); screen.size = two(one, "size");
    screen.dots.resize(static_cast<std::size_t>(screen.wide) * static_cast<std::size_t>(screen.high) * static_cast<std::size_t>(screen.frames) * 4);
    next(screen.dots.data(), screen.dots.size());
  }
  return out;
}

Machine::~Machine() {
  for (const auto& [path, section] : all) { window.drop(section.mesh); for (const Screen& one : section.screens) window.drop(one.texture); }
}

int Machine::bone(const std::string& name) const {
  const auto found = std::find_if(bones.begin(), bones.end(), [&](const Bone& one) { return one.name == name; });
  return found == bones.end() ? -1 : static_cast<int>(found - bones.begin());
}

/** Puts a section in place of the one shown. The bones of all sections are the same ones, by name. */
void Machine::take(const std::string& path, Read made) {
  for (const Bone& one : made.bones) if (bone(one.name) < 0) { bones.push_back(one); bones.back().parent = bones.back().geared = bones.back().end = -1; }
  std::vector<int> number_;
  for (std::size_t k = 0; k < made.bones.size(); k++) {
    const int mine = bone(made.bones[k].name);
    number_.push_back(mine);
    Bone& one = bones[static_cast<std::size_t>(mine)];
    one.at = made.bones[k].at; one.parent = made.parents[k].empty() ? -1 : bone(made.parents[k]);
    if (!made.geared[k].empty()) { one.geared = bone(made.geared[k]); one.times = made.bones[k].times; }
    if (!made.ends[k].empty()) { const Bone& now = made.bones[k]; one.end = bone(made.ends[k]); one.a = now.a; one.b = now.b; one.bow = now.bow; one.into = now.into; one.longness = now.longness; }
  }
  Section& section = made.section;
  for (Group& one : section.groups) { one.bone = number_[static_cast<std::size_t>(one.bone)]; one.hidden = hidden.contains(section.pieces[one.piece]); }
  section.mesh = window.mesh(section.corners, section.triangles);
  for (Screen& one : section.screens) {
    one.texture = window.texture({.width = one.wide, .height = one.high * one.frames, .dots = Dots::Plain});
    window.fill(one.texture, one.dots.data(), one.dots.size());
    one.dots = {};
  }
  if (const auto was = all.find(path); was != all.end()) {
    window.drop(was->second.mesh);
    for (const Screen& one : was->second.screens) window.drop(one.texture);
  }
  all[path] = std::move(section);
  pose();
}

bool Machine::update(float seconds) {
  bool news = false;
  for (auto one = coming.begin(); one != coming.end();) {
    if (one->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++one; continue; }
    try { take(one->first, one->second.get()); news = true; wrong.clear(); }
    catch (const std::exception& problem) { wrong = problem.what(); }          // what was there stays
    one = coming.erase(one);
  }
  if ((wait += seconds) < LOOK) return news;
  wait = 0;
  for (const std::string& path : filesIn(folder, ".part")) {
    const std::int64_t when = changed(path);
    if (known[path] == when || coming.contains(path)) continue;
    known[path] = when;
    coming.emplace(path, std::async(std::launch::async, read, path));
  }
  return news;
}

void Machine::hide(const std::set<Piece>& those) {
  hidden = those;
  for (auto& [path, section] : all) for (Group& one : section.groups) one.hidden = hidden.contains(section.pieces[one.piece]);
}

void Machine::turn(const std::string& name, Vec3 by) {
  if (const int k = bone(name); k >= 0) { bones[static_cast<std::size_t>(k)].turned = by; pose(); }
}

/** How a cable lies: from its lower end to a point in the middle that is off to the side, and on to its upper end. It is off so far
 *  that the cable is as long as it is. */
Machine::Place Machine::laid(const Bone& cable) const {
  const auto from = static_cast<std::size_t>(cable.parent), to = static_cast<std::size_t>(cable.end);
  const Mat4 &low = places[from].body, &high = places[to].body;
  const Vec3 a = across(low, cable.a - bones[from].at, 1), b = across(high, cable.b - bones[to].at, 1), up = across(low, {0, 0, 1}, 0), on = across(high, cable.into, 0);
  const Vec3 ahead = unit(b - a), bow = across(low, cable.bow, 0), out = unit(bow - ahead * dot(bow, ahead));
  const auto way = [](Vec3 p, Vec3 u, Vec3 q, Vec3 v) {      // how long one of the two curves is
    const Vec3 c = (q - p) * 3 - u * 2 - v, d = (p - q) * 2 + u + v;
    float far = 0; Vec3 last = p;
    for (int k = 1; k <= 16; k++) { const float t = static_cast<float>(k) / 16; const Vec3 next = p + (u + (c + d * t) * t) * t; far += length(next - last); last = next; }
    return far;
  };
  Vec3 middle, u, v, w;
  const auto lay = [&](float off) {
    middle = (a + b) * 0.5f + out * off;
    const float each = length(middle - a);
    u = up * each; v = ahead * each; w = on * each;
    return way(a, u, middle, v) + way(middle, v, b, w);
  };
  float least = 0, most = cable.longness;
  for (int k = 0; k < 20; k++) { const float half = (least + most) * 0.5f; (lay(half) < cable.longness ? least : most) = half; }
  lay(least);
  const Vec3 side = unit(cross(ahead, out));
  Place place;
  place.body.m = {a.x, a.y, a.z, 0, u.x, u.y, u.z, 0, middle.x, middle.y, middle.z, 0, v.x, v.y, v.z, 0};
  place.bend.m = {b.x, b.y, b.z, 0, w.x, w.y, w.z, 0};
  place.side = {side.x, side.y, side.z, cable.longness};
  return place;
}

void Machine::pose() {
  places.assign(bones.size(), {});
  std::vector<bool> done(bones.size());
  const std::function<void(std::size_t)> put = [&](std::size_t k) {
    if (done[k]) return;
    done[k] = true;                               // before its parent: a ring of bones must not go on for ever
    const Bone& one = bones[k];
    Vec3 by = one.turned, at = one.at;
    if (one.geared >= 0) by.z += bones[static_cast<std::size_t>(one.geared)].turned.z * one.times;
    if (one.parent < 0) { places[k].body = jointed(at, by); return; }
    const auto up = static_cast<std::size_t>(one.parent);
    put(up);
    places[k].body = places[up].body * jointed(at - bones[up].at, by);
  };
  for (std::size_t k = 0; k < bones.size(); k++) put(k);
  for (std::size_t k = 0; k < bones.size(); k++) if (bones[k].end >= 0 && bones[k].parent >= 0) places[k] = laid(bones[k]);
}

Box Machine::around() const {
  Box box{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
  for (const auto& [path, section] : all) for (const Group& one : section.groups) if (place(one.bone).side[3] == 0) for (int k = 0; k < 8; k++) {      // cables are between the rest
    const Vec3 p = across(place(one.bone).body, {k & 1 ? one.box.high.x : one.box.low.x, k & 2 ? one.box.high.y : one.box.low.y, k & 4 ? one.box.high.z : one.box.low.z}, 1);
    box.low = {std::min(box.low.x, p.x), std::min(box.low.y, p.y), std::min(box.low.z, p.z)}; box.high = {std::max(box.high.x, p.x), std::max(box.high.y, p.y), std::max(box.high.z, p.z)};
  }
  return box;
}

std::optional<float> Machine::hit(Vec3 from, Vec3 way) const {
  float best = std::numeric_limits<float>::max();
  for (const auto& [path, section] : all) for (const Group& one : section.groups) {
    if (one.hidden || place(one.bone).side[3] != 0) continue;    // what is behind a cable is near enough
    const Vec3 a = back(place(one.bone).body, from, 1), b = back(place(one.bone).body, way, 0);
    if (!through(one.box, a, b)) continue;
    for (std::uint32_t k = one.first; k < one.first + one.many; k += 3) {
      const Vec3 p = placeOf(section.corners[section.triangles[k]]), u = placeOf(section.corners[section.triangles[k + 1]]) - p, v = placeOf(section.corners[section.triangles[k + 2]]) - p;
      const Vec3 h = cross(b, v); const float flat = dot(u, h);
      if (std::abs(flat) < 1e-14f) continue;
      const Vec3 s = a - p, q = cross(s, u); const float x = dot(s, h) / flat, y = dot(b, q) / flat, far = dot(v, q) / flat;
      if (x >= 0 && y >= 0 && x + y <= 1 && far > 1e-4f) best = std::min(best, far);
    }
  }
  if (best == std::numeric_limits<float>::max()) return std::nullopt;
  return best;
}

}  // namespace engine
