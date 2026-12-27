// The only part that talks to the system: files that stay on the disk and are read where they are.
#pragma once

#include <cstddef>
#include <span>
#include <string>

namespace maker {

/** The whole of a file, without copying it. */
class Mapped {
public:
  explicit Mapped(const std::string& path);
  ~Mapped();
  Mapped(Mapped&& other) noexcept;
  Mapped(const Mapped&) = delete;
  Mapped& operator=(const Mapped&) = delete;
  Mapped& operator=(Mapped&&) = delete;
  const char* data() const { return static_cast<const char*>(at); }
  std::size_t size() const { return bytes; }
  /** The rows of numbers in a file of numpy. kind: how it names those numbers; shape: how the text of its shape ends, such as ", 9)". */
  template <class Row> std::span<const Row> rows(const char* kind, const char* shape) const {
    const std::size_t from = numbers(kind, shape);
    return {reinterpret_cast<const Row*>(data() + from), (bytes - from) / sizeof(Row)};
  }
private:
  std::size_t numbers(const char* kind, const char* shape) const;         // where they start
  void* at = nullptr;
  std::size_t bytes = 0;
  std::string name;
};

/** While it is there, nobody writes the ready made items: see locked in pack.py. */
class Reading {
public:
  explicit Reading(const std::string& folder);
  ~Reading();
  Reading(const Reading&) = delete;
  Reading& operator=(const Reading&) = delete;
private:
  int file;
};

}  // namespace maker
