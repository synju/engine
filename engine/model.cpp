#include "engine/model.h"

#include <simdjson.h>

#include <cstring>
#include <stdexcept>

#include "engine/stored_room.h"

namespace engine {

using simdjson::dom::element;

namespace {
std::size_t number(element one, const char* key, std::size_t other = 0) { std::uint64_t found = 0; return one[key].get(found) ? other : static_cast<std::size_t>(found); }
}  // namespace

Model readModel(const std::string& path) try {
  const std::vector<std::uint8_t> bytes = File(path).all();
  const auto wrong = [&] { return std::runtime_error(path + " is not a model"); };
  if (bytes.size() < 28 || std::memcmp(bytes.data(), "glTF", 4)) throw wrong();
  std::uint32_t words = 0;
  std::memcpy(&words, &bytes[12], 4);
  const std::size_t from = 28 + std::size_t{words};
  if (from > bytes.size()) throw wrong();
  simdjson::dom::parser parser;
  const element about = parser.parse(reinterpret_cast<const char*>(&bytes[20]), words);
  const auto piece = [&](std::size_t view, std::size_t off, std::size_t size) {
    const element one = about["bufferViews"].at(view);
    const std::size_t start = from + number(one, "byteOffset") + off;
    if (start + size > bytes.size()) throw wrong();
    return &bytes[start];
  };
  const auto numbers = [&](std::size_t which, std::size_t wide) {
    const element one = about["accessors"].at(which);
    const std::size_t many = number(one, "count") * wide;
    if (number(one, "componentType") != 5126) throw wrong();
    std::vector<float> out(many);
    std::memcpy(out.data(), piece(number(one, "bufferView"), number(one, "byteOffset"), many * 4), many * 4);
    return out;
  };

  Model made;
  for (const element mesh : about["meshes"].get_array()) for (const element part : mesh["primitives"].get_array()) {
    const element look = about["materials"].at(number(part, "material"));
    std::string_view mode;
    const bool clear = !look["alphaMode"].get(mode) && mode == "BLEND";
    Model::Shape& to = clear ? made.glass : made.solid;
    const std::uint32_t first = static_cast<std::uint32_t>(to.corners.size());
    const std::vector<float> place = numbers(number(part["attributes"], "POSITION"), 3), way = numbers(number(part["attributes"], "NORMAL"), 3);
    const std::size_t none = ~std::size_t{0}, laid = number(part["attributes"], "TEXCOORD_0", none);
    const std::vector<float> uv = laid == none ? std::vector<float>(place.size() / 3 * 2) : numbers(laid, 2);
    if (way.size() != place.size() || uv.size() / 2 != place.size() / 3) throw wrong();
    for (std::size_t k = 0; k < place.size() / 3; k++) {            // there y is up
      Corner one{};
      one.x = place[k * 3]; one.y = -place[k * 3 + 2]; one.z = place[k * 3 + 1];
      const float ways[3] = {way[k * 3], -way[k * 3 + 2], way[k * 3 + 1]};
      packedWay(ways, one);
      one.u = uv[k * 2]; one.v = laid == none ? 0 : 1 - uv[k * 2 + 1];
      to.corners.push_back(one);
    }
    const element list = about["accessors"].at(number(part, "indices"));
    const std::size_t many = number(list, "count"), size = number(list, "componentType") == 5125 ? 4 : 2;
    const std::uint8_t* at = piece(number(list, "bufferView"), number(list, "byteOffset"), many * size);
    for (std::size_t k = 0; k < many; k++) {
      std::uint32_t one = 0;
      std::memcpy(&one, at + k * size, size);
      if (first + one >= to.corners.size()) throw wrong();
      to.triangles.push_back(first + one);
    }
    if (clear) continue;
    const auto picture = [&](std::size_t k, simdjson::simdjson_result<element> which) {
      element one;
      if (which.get(one)) return;
      const element view = about["bufferViews"].at(number(about["images"].at(number(about["textures"].at(number(one, "index")), "source")), "bufferView"));
      const std::size_t length = number(view, "byteLength");
      const std::uint8_t* start = &bytes.at(from + number(view, "byteOffset"));
      if (start + length > bytes.data() + bytes.size()) throw wrong();
      made.pictures[k].assign(start, start + length);
    };
    picture(0, look["pbrMetallicRoughness"]["baseColorTexture"]); picture(1, look["emissiveTexture"]); picture(2, look["pbrMetallicRoughness"]["metallicRoughnessTexture"]);
  }
  return made;
} catch (const simdjson::simdjson_error& problem) { throw std::runtime_error(path + ": " + problem.what()); }

}  // namespace engine
