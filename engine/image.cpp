#include "engine/image.h"

#include <png.h>
#include <turbojpeg.h>

#include <algorithm>
#include <memory>
#include <stdexcept>

#include "engine/platform.h"

namespace engine {

namespace {

Image readJpg(const std::string& path, const std::vector<std::uint8_t>& bytes, int widest, Keep keep) {
  const std::unique_ptr<void, void (*)(void*)> reader(tj3Init(TJINIT_DECOMPRESS), tj3Destroy);
  if (!reader) throw std::runtime_error("JPG pictures can't be read");
  const auto check = [&](int result) { if (result) throw std::runtime_error(path + ": " + tj3GetErrorStr(reader.get())); };
  check(tj3DecompressHeader(reader.get(), bytes.data(), bytes.size()));
  const int wide = tj3Get(reader.get(), TJPARAM_JPEGWIDTH), high = tj3Get(reader.get(), TJPARAM_JPEGHEIGHT);
  tjscalingfactor part{1, 1};
  while (widest && part.denom < 8 && TJSCALED(wide, part) > widest) part.denom *= 2;
  check(tj3SetScalingFactor(reader.get(), part));
  check(tj3Set(reader.get(), TJPARAM_BOTTOMUP, 1));
  Image image{TJSCALED(wide, part), TJSCALED(high, part), {}};
  image.dots.resize(static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * (keep == Keep::One ? 1 : 4));
  check(tj3Decompress8(reader.get(), bytes.data(), bytes.size(), image.dots.data(), 0, keep == Keep::One ? TJPF_GRAY : TJPF_RGBA));
  if (keep == Keep::Two) {
    const std::size_t many = image.dots.size() / 4;
    for (std::size_t k = 0; k < many; k++) { image.dots[k * 2] = image.dots[k * 4]; image.dots[k * 2 + 1] = image.dots[k * 4 + 1]; }
    image.dots.resize(many * 2);
    image.dots.shrink_to_fit();
  }
  return image;
}

Image readPng(const std::string& path, const std::vector<std::uint8_t>& bytes, Keep keep) {
  if (keep == Keep::Two) throw std::runtime_error(path + ": only JPG pictures can be read that way");
  png_image about{};
  about.version = PNG_IMAGE_VERSION;
  const std::unique_ptr<png_image, void (*)(png_image*)> done(&about, png_image_free);
  if (!png_image_begin_read_from_memory(&about, bytes.data(), bytes.size())) throw std::runtime_error(path + ": " + about.message);
  about.format = keep == Keep::One ? PNG_FORMAT_GRAY : PNG_FORMAT_RGBA;
  Image image{static_cast<int>(about.width), static_cast<int>(about.height), {}};
  image.dots.resize(PNG_IMAGE_SIZE(about));
  if (!png_image_finish_read(&about, nullptr, image.dots.data(), -static_cast<png_int_32>(PNG_IMAGE_ROW_STRIDE(about)), nullptr)) throw std::runtime_error(path + ": " + about.message);
  return image;
}

}  // namespace

Image readImage(const std::string& path, int widest, Keep keep) { return readImage(path, File(path).all(), widest, keep); }

Image readImage(const std::string& path, const std::vector<std::uint8_t>& bytes, int widest, Keep keep) {
  if (bytes.size() > 3 && bytes[0] == 0xff && bytes[1] == 0xd8) return readJpg(path, bytes, widest, keep);
  return readPng(path, bytes, keep);
}

void writePng(const std::string& path, int width, int height, std::span<const std::uint8_t> dots) {
  std::vector<std::uint8_t> three;
  three.reserve(dots.size() / 4 * 3);
  for (std::size_t k = 0; k + 3 < dots.size(); k += 4) three.insert(three.end(), {dots[k], dots[k + 1], dots[k + 2]});
  png_image about{};
  about.version = PNG_IMAGE_VERSION;
  about.width = static_cast<png_uint_32>(width); about.height = static_cast<png_uint_32>(height);
  about.format = PNG_FORMAT_RGB;
  if (!png_image_write_to_file(&about, path.c_str(), 0, three.data(), 0, nullptr)) throw std::runtime_error(path + ": " + about.message);
}

}  // namespace engine
