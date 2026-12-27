#include "engine/stored_room.h"

#include <simdjson.h>

#include <algorithm>
#include <map>
#include <stdexcept>

namespace engine {

namespace {

using simdjson::dom::element;

float number(element from, const char* name, float other) {
  double found = 0;
  return from[name].get(found) ? other : static_cast<float>(found);
}

std::string words(element from, const char* name) {
  std::string_view found;
  return from[name].get(found) ? std::string() : std::string(found);
}

/** Three numbers; `other` if there are none. */
std::array<float, 3> three(element from, const char* name, std::array<float, 3> other) {
  simdjson::dom::array found;
  if (from[name].get(found)) return other;
  std::size_t n = 0;
  for (element one : found) if (n < 3) other[n++] = static_cast<float>(double(one));
  return other;
}

Vec3 place(element from, const char* name) { const auto v = three(from, name, {}); return {v[0], v[1], v[2]}; }

}  // namespace

/** A direction in two numbers: laid on eight sides that are folded open into a square. The shader undoes it. */
void packedWay(const float* way, Corner& into) {
  const float all = std::abs(way[0]) + std::abs(way[1]) + std::abs(way[2]);
  float x = all > 0 ? way[0] / all : 0, y = all > 0 ? way[1] / all : 0;
  if (way[2] < 0) {
    const float a = (1 - std::abs(y)) * (x < 0 ? -1.0f : 1.0f), b = (1 - std::abs(x)) * (y < 0 ? -1.0f : 1.0f);
    x = a; y = b;
  }
  into.wayX = static_cast<std::int16_t>(std::lround(std::clamp(x, -1.0f, 1.0f) * 32767));
  into.wayY = static_cast<std::int16_t>(std::lround(std::clamp(y, -1.0f, 1.0f) * 32767));
}

StoredRoom::StoredRoom(const std::string& folder_, const std::string& textures) : points(folder_ + "/room.bin"), folder(folder_) {
  simdjson::dom::parser parser;
  const std::vector<std::uint8_t> written = File(folder + "/room.json").all();
  const element about = parser.parse(reinterpret_cast<const char*>(written.data()), written.size());

  // The light: which kinds of it there are.
  const element shine = about["light"];
  lightWide = static_cast<int>(number(shine, "wide", 1)); lightRows = static_cast<int>(number(shine, "rows", 1));
  lightAll = static_cast<int>(number(shine, "layers", 0)); lightLayers = channels = static_cast<int>(number(shine, "channels", 0)); suns = static_cast<int>(number(shine, "suns", 0));
  if (simdjson::dom::array sides; !shine["shade"].get(sides) && sides.size() == 2) {
    shadeWide = static_cast<int>(std::int64_t(sides.at(0))); shadeHigh = static_cast<int>(std::int64_t(sides.at(1)));
    lightLayers += 1 + suns;
  }
  if (channels > static_cast<int>(CHANNELS)) throw std::runtime_error(folder + " has more kinds of light than the engine knows");
  std::map<std::string, int> groups;
  for (const auto [name, group] : shine["kinds"].get_object()) groups[std::string(name)] = static_cast<int>(std::int64_t(group));

  std::map<std::string, int> known;
  const auto picture = [&](const std::string& file, int widest, Keep keep, bool colour) {
    const auto [at, fresh] = known.try_emplace(file, static_cast<int>(pictures.size()));
    if (fresh) pictures.push_back({file, widest, keep, colour});
    else if (Picture& had = pictures[static_cast<std::size_t>(at->second)]; had.widest) had.widest = std::max(had.widest, widest);
    return at->second;
  };
  std::map<std::string, int> knownRows;
  for (element one : about["materials"].get_array()) {
    const std::string kind = words(one, "kind"), family = words(one, "family"), name = words(one, "name");
    const auto among = [&](std::initializer_list<const char*> list) { return std::any_of(list.begin(), list.end(), [&](const char* each) { return family == each; }); };
    Material made;
    made.name = name;
    // Whole numbers: as a float it would be the wrong corner from 16.8 million on.
    if (std::uint64_t whole = 0; !one["start"].get(whole)) made.from = static_cast<std::uint32_t>(whole);
    if (std::uint64_t whole = 0; !one["count"].get(whole)) made.corners = static_cast<std::uint32_t>(whole);
    Paint& p = made.paint;
    const auto colour = [&](const char* key, Vec3 other) { const auto v = three(one, key, {other.x, other.y, other.z}); return Vec3{v[0], v[1], v[2]}; };
    p.colour = colour("colour", p.colour); p.under = colour("other", colour("under", p.under)); p.tint = colour("tint", p.tint);
    p.rough = number(one, "rough", kind == "scan" || kind == "glass" ? 0 : kind == "paint" ? 0.42f : kind == "art" ? 0.6f : 0.5f);
    p.metal = number(one, "metal", 0); p.bump = number(one, "bump", kind == "scan" ? 1 : 0); p.grain = number(one, "grain", p.grain);
    p.glow = number(one, "glow", 0); p.coat = number(one, "coat", 0); p.wear = number(one, "wear", p.wear); p.underMetal = number(one, "under_metal", p.underMetal);
    p.saturation = number(one, "saturation", 1); p.value = number(one, "value", 1); p.shade = number(one, "shade", 1); p.dirt = number(one, "dirt", 0);
    p.grime = number(one, "grime", 0); p.age = number(one, "age", 0); p.through = number(one, "through", 0);
    if (const auto lamp = groups.find(words(one, "lamp")); lamp != groups.end()) p.lamp = lamp->second;
    if (kind == "scan") {
      const std::string texture = words(one, "texture"), place = textures + "/" + texture;
      const int widest = among({"wall", "floor", "ceiling", "boards", "tiles", "facade", "hard ground", "outer sheet", "outer boards"}) ? 2048 : 1024;
      made.surface = Surface::Scan; made.repeated = true;
      made.picture = picture(place + "_diff.jpg", widest, Keep::Four, true);
      made.way = picture(place + "_nor.jpg", widest, Keep::Two, false);
      if (p.rough <= 0) made.rough = picture(place + "_rough.jpg", 1024, Keep::One, false);
      p.mown = family == "lawn" ? 1.0f : 0.0f;
      if (among({"wall", "floor", "ceiling", "tiles", "facade", "hard ground", "lawn", "soil", "dirt", "gravel", "asphalt"})) {
        const Layout& layout = layoutOf(texture);
        made.surface = layout.surface;
        p.turnBy = layout.turn; p.keep = layout.keep; p.snap = layout.snap; p.many = layout.many; p.from = {layout.from[0], layout.many[1] - layout.from[1]};
        p.rowsMany = static_cast<float>(layout.joints.size()); p.rowStep = static_cast<float>(layout.step); p.along = layout.along;
        if (!layout.joints.empty()) {
          const auto [at, fresh] = knownRows.try_emplace(texture, static_cast<int>(rowMaps.size()));
          if (fresh) rowMaps.push_back(rowMap(layout));
          made.rows = at->second;
        }
      }
    } else if (kind == "art") {
      made.surface = Surface::Art;
      made.picture = picture(folder + "/" + words(one, "picture"), 0, Keep::Four, true);
    } else if (kind == "leaf") made.surface = name.starts_with("petal") ? Surface::Petal : name == "leaf grass" ? Surface::Grass : Surface::Leaf;
    else if (kind == "paint") made.surface = Surface::Paint;
    else if (kind == "cardboard") made.surface = Surface::Board;
    else if (kind == "glass") made.surface = Surface::Glass;
    materials.push_back(made);
  }

  // Times of day.
  condition = words(about, "condition");
  seed = static_cast<int>(number(about, "seed", 0));
  for (const auto [name, one] : about["times"].get_object()) {
    Time time;
    time.name = std::string(name);
    const auto list = [&](const char* key, std::array<Vec3, CHANNELS>& into) {
      std::size_t n = 0;
      for (element row : one[key].get_array()) {
        std::array<float, 3> v{}; std::size_t k = 0;
        for (element part : row.get_array()) if (k < 3) v[k++] = static_cast<float>(double(part));
        if (n < CHANNELS) into[n++] = {v[0], v[1], v[2]};
      }
    };
    list("day", time.day); list("bulbs", time.bulbs);
    time.sky = place(one, "sky"); time.tint = place(one, "tint");
    bool yes = false;
    time.lit = !one["lit"].get(yes) && yes;
    time.dark = !one["dark"].get(yes) && yes;
    time.exposure = number(one, "exposure", 0); time.outer = number(one, "outer", 1); time.looks = number(one, "looks", 0.16f);
    if (element sun; !one["sun"].get(sun) && sun.is_object()) {
      time.sunny = true;
      time.sunWay = unit(place(sun, "way")); time.sun = place(sun, "colour") * number(sun, "strength", 0); time.soft = number(sun, "soft", 0.01f);
    }
    times.push_back(time);
  }
  if (times.empty()) throw std::runtime_error(folder + " has no time of day");

  for (element one : about["lamps"].get_array()) {
    Lamp lamp;
    lamp.kind = words(one, "kind"); lamp.group = groups[lamp.kind];
    lamp.at = place(one, "at"); lamp.axis = place(one, "axis"); lamp.colour = place(one, "colour"); lamp.thick = number(one, "thick", 0.01f);
    std::array<float, 6> seen{}; std::size_t k = 0;
    for (element part : one["seen"].get_array()) if (k < 6) seen[k++] = static_cast<float>(double(part));
    lamp.low = {seen[1], seen[3], seen[5]}; lamp.high = {seen[0], seen[2], seen[4]};
    lamp.reach = {place(one, "from"), place(one, "to")};
    lamps.push_back(lamp);
  }
  for (element one : about["rooms"].get_array()) zones.push_back({{place(one, "low"), place(one, "high")}, place(one, "eye")});
  areas = static_cast<int>(number(about, "areas", 1));
  size = place(about, "size"); top = number(about, "top", 3);
  { std::size_t k = 0; for (element part : about["plot"].get_array()) if (k < 4) plot[k++] = static_cast<float>(double(part)); }
  const element floor = about["ground"];
  groundWide = static_cast<int>(number(floor, "wide", 1)); groundHigh = static_cast<int>(number(floor, "high", 1)); groundSide = number(floor, "side", 1);
  const element grass = about["lawn"];
  lawn = {number(grass, "tall", 0), number(grass, "side", 1), static_cast<int>(number(grass, "wide", 0)), static_cast<int>(number(grass, "high", 0)), static_cast<int>(number(grass, "fine", 1)), static_cast<int>(number(grass, "look", -1))};
  if (lawn.material >= 0) grassSize = number(about["materials"].at(static_cast<std::size_t>(lawn.material)), "size", 1);
  if (element world; !about["around"].get(world) && world.is_object()) {
    aroundName = words(world, "picture");
    std::string mask = aroundName;
    if (const auto at = mask.find("around_"); at != std::string::npos) mask.replace(at, 7, "skymask_");
    if (const auto at = mask.find(".jpg"); at != std::string::npos) mask.replace(at, 4, ".png");
    around = picture(textures + "/" + aroundName, 8192, Keep::Four, true); skyMask = picture(textures + "/" + mask, 0, Keep::One, false);
    heading = number(world, "heading", 0); dome = number(world, "far", 30); middle = place(world, "middle"); below = number(world, "ground", 0);
  }

  std::size_t n = 1;
  for (element one : about["copies"].get_array()) if (n < LEVELS) apart[n++] = static_cast<float>(double(one));
  if (n != LEVELS || about["copies"].get_array().size() != LEVELS - 1) throw std::runtime_error(folder + " has another number of simpler copies than the engine knows");
  for (element one : about["ways"].get_array()) ways.push_back({static_cast<int>(number(one, "from", 0)), static_cast<int>(number(one, "to", 0)), place(one, "way"), {place(one, "low"), place(one, "high")}});
  for (element one : about["solids"].get_array()) {
    float v[6]{}; std::size_t k = 0;
    for (element part : one.get_array()) if (k < 6) v[k++] = static_cast<float>(double(part));
    solids.push_back({{v[0], v[1], v[2]}, {v[3], v[4], v[5]}});
  }
  if (simdjson::dom::array list; !about["loose"].get(list)) for (std::uint64_t at = 0; element one : list) {
    Loose thing;
    const element shape = one["shape"];
    thing.name = words(one, "name"); thing.kind = words(shape, "kind"); thing.points = static_cast<std::uint32_t>(std::uint64_t(one["points"])); thing.triangles = static_cast<std::uint32_t>(std::uint64_t(one["triangles"]));
    for (element group : one["groups"].get_array()) thing.parts.push_back({static_cast<int>(std::int64_t(group.at(2))), static_cast<std::uint32_t>(std::uint64_t(group.at(0))), static_cast<std::uint32_t>(std::uint64_t(group.at(1)))});
    thing.at = place(one, "at"); thing.grams = number(one, "grams", 10);
    std::size_t k = 0;
    for (element part : one["rot"].get_array()) if (k < 9) thing.turn[k++] = static_cast<float>(double(part));
    thing.half = place(shape, "half"); thing.axis = place(shape, "axis"); thing.start = number(shape, "r0", 0); thing.end = number(shape, "r1", 0); thing.high = number(shape, "h", 0);
    thing.from = at; at += std::uint64_t{thing.points} * 36 + std::uint64_t{thing.triangles} * 12;
    loose.push_back(thing);
  }
  if (simdjson::dom::array list; !about["hangs"].get(list)) for (element one : list) hangs.push_back({{place(one, "low"), place(one, "high")}, place(one, "pivot"), number(one, "grams", 100)});
  if (simdjson::dom::array list; !about["voids"].get(list)) for (element one : list) {
    std::array<float, 4> box{}; std::size_t k = 0;
    for (const double v : one.get_array()) if (k < 4) box[k++] = static_cast<float>(v);
    const float x = size.x / 2 - 0.05f, y = size.y / 2 - 0.05f;             // open on the sides where the building ends
    if (box[0] < -x) box[0] -= 0.5f;
    if (box[1] < -y) box[1] -= 0.5f;
    if (box[2] > x) box[2] += 0.5f;
    if (box[3] > y) box[3] += 0.5f;
    if (voids.size() < VOIDS) voids.push_back(box);
  }
  left = place(about, "drone");
  reach = place(about, "reach"); eye = place(about, "eye"); look = place(about, "look");
  many = std::uint64_t(about["points"]);

  // pieces.bin: the zone of each piece, its box, then the rows.
  File cut(folder + "/pieces.bin");
  const std::size_t count = std::uint64_t(about["pieces"]), lines = std::uint64_t(about["rows"]);
  constexpr std::size_t WIDE = 2 + LEVELS * 2;
  std::vector<float> boxes(count * 6);
  std::vector<std::int32_t> numbers(lines * WIDE);
  std::vector<std::int32_t> its(count);
  cut.read(0, its.data(), count * 4);
  zoneOf.assign(its.begin(), its.end());
  cut.read(count * 4, boxes.data(), boxes.size() * 4);
  cut.read(count * 28, numbers.data(), numbers.size() * 4);
  for (std::size_t k = 0; k < count; k++) { const float* b = &boxes[k * 6]; pieces.push_back({{b[0], b[1], b[2]}, {b[3], b[4], b[5]}}); }
  rows.resize(count);
  for (std::size_t k = 0; k < lines; k++) {
    const std::int32_t* line = &numbers[k * WIDE];
    Row row{line[0], {}, {}};
    for (std::size_t level = 0; level < LEVELS; level++) { row.from[level] = static_cast<std::uint32_t>(line[2 + level * 2]); row.count[level] = static_cast<std::uint32_t>(line[3 + level * 2]); }
    if (row.material < 0 || static_cast<std::size_t>(row.material) >= materials.size()) throw std::runtime_error(folder + "/pieces.bin does not belong to its room.json");
    rows.at(static_cast<std::size_t>(line[1])).push_back(row);
  }
  if (std::uint64_t others = 0; !about["placed"].get(others) && others) {
    if (others >= count) throw std::runtime_error(folder + " has no shapes of its own");
    File file(folder + "/placed.bin");
    std::vector<std::array<std::int32_t, 16>> lines_(others);
    file.read(0, lines_.data(), others * 64);
    std::uint64_t next = many;
    for (const auto& line : lines_) {
      Placed one{line[0], line[1], {}, static_cast<std::uint32_t>(line[14]), static_cast<std::uint32_t>(line[15]), next};
      std::memcpy(one.to.data(), &line[2], 48);
      if (one.like < 0 || static_cast<std::uint64_t>(one.like) >= count - others || std::uint64_t{one.from} + one.many > many) throw std::runtime_error(folder + "/placed.bin does not belong to its room.json");
      next += one.many;
      placed.push_back(one);
    }
  }
  // What lets no light through first, then what glows, then glass, so each can be drawn in one go.
  const auto group = [&](const Row& row) { const Material& one = materials[static_cast<std::size_t>(row.material)]; return one.surface == Surface::Glass ? 2 : one.shines() ? 1 : 0; };
  for (std::vector<Row>& list : rows) std::stable_sort(list.begin(), list.end(), [&](const Row& a, const Row& b) { return group(a) < group(b); });
  first.resize(count);
  for (std::size_t k = 0; k < count; k++) for (std::size_t level = 0; level < LEVELS; level++) {
    std::size_t like = 0;
    while (!std::all_of(rows[k].begin(), rows[k].end(), [&](const Row& row) { return row.from[like] == row.from[level] && row.count[like] == row.count[level]; })) like++;
    first[k][level] = static_cast<int>(like);
  }
}

StoredRoom::Chunk StoredRoom::loadFrom(std::size_t material) const {
  Chunk chunk;
  File file(points);
  for (std::size_t k = material; k < materials.size(); k++) {
    const Material& one = materials[k];
    if (!one.corners) continue;
    const std::size_t from = chunk.triangles.size();
    chunk.triangles.resize(from + one.corners);
    file.read(many * (shadeWide ? 48 : 40) + std::uint64_t{one.from} * 4, &chunk.triangles[from], std::size_t{one.corners} * 4);
    chunk.parts.push_back({static_cast<int>(k), static_cast<std::uint32_t>(from), one.corners});
  }
  sorted(chunk);
  gather(file, chunk, false);
  return chunk;
}

StoredRoom::Chunk StoredRoom::loadLoose(std::size_t which) const {
  const Loose& one = loose.at(which);
  Chunk chunk;
  File file(folder + "/loose.bin");
  const std::size_t n = one.points;
  std::vector<float> all(n * 9);
  file.read(one.from, all.data(), n * 36);
  chunk.triangles.resize(std::size_t{one.triangles} * 3); chunk.parts = one.parts;
  file.read(one.from + n * 36, chunk.triangles.data(), chunk.triangles.size() * 4);
  if (std::any_of(chunk.triangles.begin(), chunk.triangles.end(), [&](std::uint32_t k) { return k >= n; })) throw std::runtime_error(folder + "/loose.bin does not belong to its room.json");
  chunk.corners.resize(n);
  for (std::size_t k = 0; k < n; k++) {
    Corner& corner = chunk.corners[k];
    corner.x = all[k * 3]; corner.y = all[k * 3 + 1]; corner.z = all[k * 3 + 2];
    packedWay(&all[n * 3 + k * 3], corner);
    corner.u = all[n * 6 + k * 2]; corner.v = all[n * 6 + k * 2 + 1];
    corner.more = static_cast<std::uint32_t>(std::lround(std::clamp(all[n * 8 + k], 0.0f, 1.0f) * 63)) << 26;
  }
  sorted(chunk);
  return chunk;
}

void StoredRoom::sorted(Chunk& chunk) const {
  const auto group = [&](const Part& part) { const Material& one = materials.at(static_cast<std::size_t>(part.material)); return one.surface == Surface::Glass ? 2 : one.shines() ? 1 : 0; };
  std::stable_sort(chunk.parts.begin(), chunk.parts.end(), [&](const Part& a, const Part& b) { return group(a) < group(b); });
  std::vector<std::uint32_t> all;
  all.reserve(chunk.triangles.size());
  for (Part& part : chunk.parts) {
    const std::uint32_t from = static_cast<std::uint32_t>(all.size());
    all.insert(all.end(), chunk.triangles.begin() + part.from, chunk.triangles.begin() + part.from + part.corners);
    part.from = from;
    if (group(part) < 2) chunk.solid = from + part.corners;
    if (group(part) < 1) chunk.dark = chunk.solid;
  }
  chunk.triangles.swap(all);
}

std::uint64_t StoredRoom::lightLayer(int layer) const {
  const int in = layer < channels ? layer : layer - channels + lightAll - 1 - suns;       // those of the windows are the last
  return static_cast<std::uint64_t>(lightWide) * static_cast<std::uint64_t>(lightRows) * 4 * static_cast<std::uint64_t>(in);
}

std::vector<StoredRoom::Part> StoredRoom::parts(std::size_t piece, int level) const {
  std::vector<Part> made;
  std::uint32_t from = 0;
  for (const Row& row : rows[piece]) if (const std::uint32_t corners = row.count[static_cast<std::size_t>(level)] * 3) { made.push_back({row.material, from, corners}); from += corners; }
  return made;
}

std::pair<std::uint64_t, const StoredRoom::Placed*> StoredRoom::point(std::uint64_t number) const {
  if (number < many || placed.empty()) return {number, nullptr};
  const Placed& one = *(std::upper_bound(placed.begin(), placed.end(), number, [](std::uint64_t n, const Placed& p) { return n < p.number; }) - 1);
  return {one.from + (number - one.number), &one};
}

namespace {
void stand(const StoredRoom::Placed& one, float& x, float& y, float& z) {
  const auto row = [&](std::size_t k) { return one.to[k] * x + one.to[k + 1] * y + one.to[k + 2] * z + one.to[k + 3]; };
  const float a = row(0), b = row(4), c = row(8);
  x = a; y = b; z = c;
}
}  // namespace

StoredRoom::Chunk StoredRoom::load(File& file, std::size_t piece, int level, bool numbered) const {
  if (const Placed* one = placedAt(piece)) {
    Chunk chunk = load(file, static_cast<std::size_t>(one->like), level, numbered);
    for (Corner& corner : chunk.corners) stand(*one, corner.x, corner.y, corner.z);
    for (std::uint32_t& number : chunk.numbers) number = static_cast<std::uint32_t>(one->number + (number - one->from));
    return chunk;
  }
  Chunk chunk;
  const std::size_t at = static_cast<std::size_t>(level);
  for (const Row& row : rows[piece]) {
    if (!row.count[at]) continue;
    const std::size_t from = chunk.triangles.size(), corners = std::size_t{row.count[at]} * 3;
    chunk.triangles.resize(from + corners);
    file.read(many * (shadeWide ? 48 : 40) + std::uint64_t{row.from[at]} * 12, &chunk.triangles[from], corners * 4);
    chunk.parts.push_back({row.material, static_cast<std::uint32_t>(from), static_cast<std::uint32_t>(corners)});
    const Material& look_ = materials[static_cast<std::size_t>(row.material)];
    if (look_.surface != Surface::Glass) { chunk.solid = static_cast<std::uint32_t>(chunk.triangles.size()); if (!look_.shines()) chunk.dark = chunk.solid; }
  }

  gather(file, chunk, numbered);
  return chunk;
}

void StoredRoom::gather(File& file, Chunk& chunk, bool numbered) const {
  // Which points it uses, in the order of the file: from here on only those count, numbered from 0.
  std::vector<std::uint32_t> wanted;
  std::uint32_t lowest = ~0u, highest = 0;
  for (const std::uint32_t one : chunk.triangles) { lowest = std::min(lowest, one); highest = std::max(highest, one); }
  if (highest >= many && !chunk.triangles.empty()) throw std::runtime_error(points + " is damaged");
  if (!chunk.triangles.empty() && highest - lowest < 16 * chunk.triangles.size()) {      // close together, as nearly always: a table is quicker than sorting
    std::vector<std::uint32_t> table(std::size_t{highest - lowest} + 1, 0);
    for (const std::uint32_t one : chunk.triangles) table[one - lowest] = 1;
    for (std::size_t k = 0; k < table.size(); k++) if (table[k]) { table[k] = static_cast<std::uint32_t>(wanted.size()); wanted.push_back(lowest + static_cast<std::uint32_t>(k)); }
    for (std::uint32_t& one : chunk.triangles) one = table[one - lowest];
  } else {
    std::vector<std::uint64_t> used(chunk.triangles.size());
    for (std::size_t k = 0; k < used.size(); k++) used[k] = std::uint64_t{chunk.triangles[k]} << 32 | k;
    std::sort(used.begin(), used.end());
    for (const std::uint64_t one : used) {
      const std::uint32_t point = static_cast<std::uint32_t>(one >> 32);
      if (wanted.empty() || wanted.back() != point) wanted.push_back(point);
      chunk.triangles[one & 0xffffffffu] = static_cast<std::uint32_t>(wanted.size() - 1);
    }
  }

  // Points that lie close together in the file are read in one go.
  chunk.corners.resize(wanted.size());
  std::vector<float> place, way, spot, edge, site, shaded;
  for (std::size_t a = 0; a < wanted.size();) {
    std::size_t b = a + 1;
    while (b < wanted.size() && wanted[b] - wanted[b - 1] <= 256) b++;
    const std::uint64_t from = wanted[a];
    const std::size_t count = wanted[b - 1] - wanted[a] + 1;
    place.resize(count * 3); way.resize(count * 3); spot.resize(count * 2); edge.resize(count); site.resize(count);
    file.read(from * 12, place.data(), count * 12);
    if (numbered) {                               // only for what is solid: where they are is all it needs
      for (; a < b; a++) { const std::size_t k = wanted[a] - from; chunk.corners[a].x = place[k * 3]; chunk.corners[a].y = place[k * 3 + 1]; chunk.corners[a].z = place[k * 3 + 2]; }
      continue;
    }
    file.read(many * 12 + from * 12, way.data(), count * 12);
    file.read(many * 24 + from * 8, spot.data(), count * 8);
    file.read(many * 32 + from * 4, edge.data(), count * 4);
    file.read(many * 36 + from * 4, site.data(), count * 4);
    if (shadeWide) { shaded.resize(count * 2); file.read(many * 40 + from * 8, shaded.data(), count * 8); }
    for (; a < b; a++) {
      const std::size_t k = wanted[a] - from;
      Corner& corner = chunk.corners[a];
      corner.x = place[k * 3]; corner.y = place[k * 3 + 1]; corner.z = place[k * 3 + 2];
      corner.u = spot[k * 2]; corner.v = spot[k * 2 + 1];
      packedWay(&way[k * 3], corner);
      if (shadeWide) { corner.shadeX = static_cast<std::uint16_t>(std::lround(shaded[k * 2] * 65535)); corner.shadeY = static_cast<std::uint16_t>(std::lround(shaded[k * 2 + 1] * 65535)); }
      const bool door = edge[k] > 3.5f, out = !door && edge[k] > 1.5f;      // part of a doorway, or outside: see doorways in live.py
      corner.more = static_cast<std::uint32_t>(site[k] + 0.5f) | (out ? 1u << 24 : 0u) | (door ? 1u << 25 : 0u) | static_cast<std::uint32_t>(std::lround(std::clamp(edge[k] - (door ? 4.0f : out ? 2.0f : 0.0f), 0.0f, 1.0f) * 63)) << 26;
    }
  }
  if (numbered) chunk.numbers = std::move(wanted);
}

std::vector<std::uint8_t> StoredRoom::light(int layer) const {
  const std::size_t bytes = static_cast<std::size_t>(lightWide) * static_cast<std::size_t>(lightRows) * 4;
  std::vector<std::uint8_t> all(bytes);
  File(lightFile()).read(lightLayer(layer), all.data(), bytes);
  return all;
}

std::vector<StoredRoom::Sample> StoredRoom::samples() const {
  constexpr std::uint64_t EVERY = 211, AT_ONCE = 1 << 16;
  struct Found { int zone; std::size_t site; float open; };
  std::vector<Found> found;
  File file(points);
  std::vector<float> place(AT_ONCE * 3), edge(AT_ONCE), site(AT_ONCE), shaded(shadeWide ? AT_ONCE * 2 : 0);
  const std::vector<std::uint8_t> dark = shadeWide ? shade() : std::vector<std::uint8_t>{};
  const int last = static_cast<int>(zones.size()) - 1;
  for (std::uint64_t from = 0; from < many; from += AT_ONCE) {
    const std::size_t count = std::min(AT_ONCE, many - from);
    file.read(from * 12, place.data(), count * 12);
    file.read(many * 32 + from * 4, edge.data(), count * 4);
    file.read(many * 36 + from * 4, site.data(), count * 4);
    if (shadeWide) file.read(many * 40 + from * 8, shaded.data(), count * 8);
    for (std::size_t k = (EVERY - from % EVERY) % EVERY; k < count; k += EVERY) {
      int zone = -1;
      if (edge[k] > 1.5f && edge[k] < 3.5f) {
        zone = last;
        for (int one = areas; one < last; one++) if (holds(zones[static_cast<std::size_t>(one)].box, {place[k * 3], place[k * 3 + 1], place[k * 3 + 2]})) { zone = one; break; }
      }
      float open = 0;
      if (shadeWide) {
        const auto x = static_cast<std::size_t>(shaded[k * 2] * static_cast<float>(shadeWide)), y = static_cast<std::size_t>(shaded[k * 2 + 1] * static_cast<float>(shadeHigh));
        open = static_cast<float>(dark.at(y * static_cast<std::size_t>(shadeWide) + x)) / 255;
      }
      found.push_back({zone, static_cast<std::size_t>(site[k] + 0.5f), open});
    }
  }
  // And of what is there once more, for each thing: one in several pieces has the same points in each.
  for (std::size_t n = 0; n < placed.size(); n++) {
    const Placed& one = placed[n];
    if (n && placed[n - 1].from == one.from && placed[n - 1].lights == one.lights) continue;
    place.resize(std::size_t{one.many} * 3); edge.resize(one.many); site.resize(one.many);
    file.read(std::uint64_t{one.from} * 12, place.data(), place.size() * 4);
    file.read(many * 32 + std::uint64_t{one.from} * 4, edge.data(), edge.size() * 4);
    file.read(many * 36 + std::uint64_t{one.from} * 4, site.data(), site.size() * 4);
    for (std::size_t k = 0; k < one.many; k += EVERY) {
      int zone = -1;
      if (edge[k] > 1.5f && edge[k] < 3.5f) {
        zone = last;
        Vec3 at{place[k * 3], place[k * 3 + 1], place[k * 3 + 2]};
        stand(one, at.x, at.y, at.z);
        for (int z = areas; z < last; z++) if (holds(zones[static_cast<std::size_t>(z)].box, at)) { zone = z; break; }
      }
      found.push_back({zone, static_cast<std::size_t>(site[k] + 0.5f + static_cast<float>(one.lights)), 0});
    }
  }
  std::vector<Sample> out(found.size());
  const std::size_t bytes = static_cast<std::size_t>(lightWide) * static_cast<std::size_t>(lightRows) * 4;
  File lit(folder + "/light.bin");
  std::vector<std::uint8_t> dots(bytes);
  const int windows = shadeWide ? lightAll - 1 - suns : lightAll;
  for (int layer = 0; layer < lightAll; layer++) {
    // What lamps give straight goes with the lamps' own, what windows do with the sky and the suns.
    const std::size_t channel = static_cast<std::size_t>(layer < channels ? layer : layer < windows ? layer - channels + 1 + suns : layer - windows);
    if (channel >= CHANNELS) continue;
    lit.read(bytes * static_cast<std::size_t>(layer), dots.data(), bytes);
    for (std::size_t k = 0; k < found.size(); k++) {
      const std::uint8_t* dot = &dots.at(found[k].site * 4);
      const float power = std::exp2(static_cast<float>(dot[3]) - 136) * (layer < windows ? 1 : found[k].open);
      const auto part = [&](std::size_t i) { return (static_cast<float>(dot[i]) + 0.5f) * power; };
      out[k].zone = found[k].zone;
      out[k].light[channel] = out[k].light[channel] + Vec3{part(0), part(1), part(2)};
    }
  }
  return out;
}

std::vector<std::uint8_t> StoredRoom::shade() const { return File(folder + "/shade.bin").all(); }

std::vector<std::uint8_t> StoredRoom::ground() const {
  std::vector<std::uint8_t> bytes = File(folder + "/ground.bin").all();
  const std::size_t spots = static_cast<std::size_t>(groundWide) * static_cast<std::size_t>(groundHigh);
  if (bytes.size() >= 2 * spots) return bytes;
  // Saved before it held how low rain falls: then the rooms are its only roofs.
  bytes.resize(spots);
  std::vector<std::uint8_t> both(2 * spots);
  constexpr float WALL = 0.15f;
  for (std::size_t k = 0; k < spots; k++) {
    const float x = plot[0] + (static_cast<float>(k % static_cast<std::size_t>(groundWide)) + 0.5f) * groundSide, y = plot[1] + (static_cast<float>(k / static_cast<std::size_t>(groundWide)) + 0.5f) * groundSide;
    float roof = 0;
    for (std::size_t n = 0; n + 1 < zones.size(); n++) {
      const Box& box = zones[n].box;
      if (x > box.low.x - WALL && x < box.high.x + WALL && y > box.low.y - WALL && y < box.high.y + WALL && (static_cast<int>(n) >= areas || inVoid({x, y, 0}) <= WALL)) roof = std::max(roof, box.high.z);
    }
    both[2 * k] = bytes[k]; both[2 * k + 1] = static_cast<std::uint8_t>(std::clamp(std::ceil(roof * 20), 0.0f, 255.0f));
  }
  return both;
}
float StoredRoom::inVoid(Vec3 p) const {
  float most = -1000;
  for (const auto& v : voids) most = std::max(most, std::min({p.x - v[0], p.y - v[1], v[2] - p.x, v[3] - p.y}));
  return most;
}
std::vector<std::uint8_t> StoredRoom::lawnPlaces() const { return File(folder + "/lawn.bin").all(); }

}  // namespace engine
