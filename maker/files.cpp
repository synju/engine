#include "files.h"

#include <fcntl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstring>
#include <stdexcept>
#include <utility>

namespace maker {

Mapped::Mapped(const std::string& path) : name(path) {
  const int file = open(path.c_str(), O_RDONLY | O_CLOEXEC);
  struct stat about {};
  if (file >= 0 && fstat(file, &about) == 0 && about.st_size > 0) {
    bytes = static_cast<std::size_t>(about.st_size);
    at = mmap(nullptr, bytes, PROT_READ, MAP_SHARED, file, 0);
  }
  if (file >= 0) close(file);
  if (!at || at == MAP_FAILED) throw std::runtime_error("cannot read " + path);
}
Mapped::~Mapped() { if (at) munmap(at, bytes); }
Mapped::Mapped(Mapped&& other) noexcept : at(std::exchange(other.at, nullptr)), bytes(other.bytes), name(std::move(other.name)) {}

std::size_t Mapped::numbers(const char* kind, const char* shape) const {
  const char* text = data();
  if (bytes < 12 || std::memcmp(text, "\x93NUMPY", 6) != 0) throw std::runtime_error("not numbers: " + name);
  const auto byte = [&](std::size_t n) { return static_cast<std::size_t>(static_cast<unsigned char>(text[n])); };
  const bool old = text[6] == 1;
  const std::size_t many = byte(8) | byte(9) << 8 | (old ? 0 : byte(10) << 16 | byte(11) << 24), from = (old ? 10 : 12) + many;
  if (from > bytes) throw std::runtime_error("not numbers: " + name);
  const std::string about(text + (old ? 10 : 12), many);
  if (about.find(std::string("'") + kind + "'") == std::string::npos || about.find("'fortran_order': False") == std::string::npos || about.find(std::string(shape) + ", }") == std::string::npos)
    throw std::runtime_error("other numbers than expected: " + name);
  return from;
}

Reading::Reading(const std::string& folder) : file(open((folder + "/.lock").c_str(), O_RDONLY | O_CLOEXEC)) {
  if (file >= 0) flock(file, LOCK_SH);            // no such file: nobody writes them here
}
Reading::~Reading() { if (file >= 0) close(file); }

}  // namespace maker
