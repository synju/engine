// The ready made things in full detail, as fine.py saved them. They stay on the disk and are read where they are: each is there once, however often it is used.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "files.h"
#include "refine.h"
#include "value.h"

namespace maker {

struct Whole {
  std::string name;
  int variant = 0;
  std::vector<std::string> materials;             // how each is made
  Value::List words;                              // of the drone instead: what its materials look like
  Triple low{}, high{};
  Detailed data;
};

class Fine {
public:
  /** from: the folder with fine.json. */
  explicit Fine(const std::string& from) : Fine(from, Reading(from)) {}
  const Whole& of(const std::string& name, int variant, const Value::Dict& sizes = {}) const;
  /** A small copy of a picture, 512 x 512 dots of 3 bytes, or nothing. */
  std::span<const unsigned char> picture(const std::string& name) const;

  const std::string folder;
private:
  Fine(const std::string& from, const Reading& meanwhile);
  Mapped point, tri, slot, spot, site, probe, probeSlot, face, pictures;
  std::vector<Whole> all;
  std::map<std::string, std::size_t> number, pictureOf;
};

}  // namespace maker
