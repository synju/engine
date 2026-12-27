// Writes a finished room, the same files as live.py. The only part that writes anything.
#include <cstdio>
#include <filesystem>
#include <memory>
#include <stdexcept>

#include "finished.h"

namespace maker {
namespace {

namespace fs = std::filesystem;

class Written {
public:
  explicit Written(const fs::path& to) : path(to), file(std::fopen(to.c_str(), "wb")) { if (!file) fail(); }
  ~Written() { if (file) std::fclose(file); }
  Written(const Written&) = delete;
  Written& operator=(const Written&) = delete;
  void put(const void* data, std::size_t bytes) { if (bytes && std::fwrite(data, 1, bytes, file) != bytes) fail(); }
  template <class T> void put(const std::vector<T>& all) { put(all.data(), all.size() * sizeof(T)); }
  /** Some numbers of each of many rows, a lot of rows at a time. */
  template <std::size_t N, class Of> void rows(std::size_t many, Of of) {
    constexpr std::size_t LOT = 1 << 16;
    std::vector<std::array<float, N>> lot;
    for (std::size_t from = 0; from < many; from += LOT) {
      lot.resize(std::min(LOT, many - from));
      for (std::size_t n = 0; n < lot.size(); n++) lot[n] = of(from + n);
      put(lot);
    }
  }
  void done() { const bool fine = std::fclose(std::exchange(file, nullptr)) == 0; if (!fine) fail(); }
private:
  [[noreturn]] void fail() const { throw std::runtime_error("cannot write " + path.string()); }
  fs::path path;
  std::FILE* file;
};

template <class T> void writeAll(const fs::path& to, const T& all) { Written file(to); file.put(all.data(), all.size() * sizeof(*all.data())); file.done(); }

}  // namespace

void store(const Finished& room, const std::string& folder) {
  const fs::path last = fs::absolute(folder).lexically_normal(), to = last.has_filename() ? last : last.parent_path();
  if (fs::exists(to) && (!fs::is_directory(to) || (!fs::is_empty(to) && !fs::exists(to / "room.json")))) throw std::runtime_error("there is something else in " + to.string());
  const fs::path fresh = to.string() + ".new";
  fs::remove_all(fresh);
  fs::create_directories(fresh);
  try {
    for (const auto& [from, name] : room.pictures) fs::copy_file(from, fresh / name, fs::copy_options::overwrite_existing);
    writeAll(fresh / "loose.bin", room.loose);
    writeAll(fresh / "light.bin", room.light);
    writeAll(fresh / "ground.bin", room.ground);
    writeAll(fresh / "shade.bin", room.shade);
    if (!room.lawn.empty()) writeAll(fresh / "lawn.bin", room.lawn);
    {
      Written file(fresh / "pieces.bin");
      file.put(room.pieces.zone); file.put(room.pieces.box); file.put(room.pieces.rows);
      file.done();
    }
    writeAll(fresh / "placed.bin", room.pieces.placed);
    {
      Written file(fresh / "room.bin");
      const auto& p = room.points;
      file.rows<3>(p.size(), [&](std::size_t n) { return std::array{p[n][0], p[n][1], p[n][2]}; });
      file.rows<3>(p.size(), [&](std::size_t n) { return std::array{p[n][3], p[n][4], p[n][5]}; });
      file.rows<2>(p.size(), [&](std::size_t n) { return std::array{p[n][6], p[n][7]}; });
      file.rows<1>(p.size(), [&](std::size_t n) { return std::array{p[n][8]}; });
      file.rows<1>(p.size(), [&](std::size_t n) { return std::array{static_cast<float>(room.lightOf[n])}; });
      file.put(room.inShade);
      file.put(room.triangles);
      file.done();
    }
    writeAll(fresh / "room.json", room.about);
  } catch (...) {
    std::error_code ignored;
    fs::remove_all(fresh, ignored);               // half a room is of no use, and large
    throw;
  }
  fs::remove_all(to);
  fs::rename(fresh, to);
}

void relight(const Finished& room, const std::string& folder) {
  const fs::path to = folder;
  const auto swap = [&](const char* name, const auto& all) {
    const fs::path fresh = to / (std::string(name) + ".new");
    writeAll(fresh, all);
    fs::rename(fresh, to / name);
  };
  swap("light.bin", room.light); swap("ground.bin", room.ground); swap("shade.bin", room.shade);
  swap("room.json", room.about);                  // the last: until then it says that the light is rough
}

}  // namespace maker
