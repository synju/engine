// The ready made items, as pack.py saved them: loaded once, used by every room.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "files.h"
#include "sums.h"
#include "value.h"

namespace maker {

struct Part {
  std::string name;
  int variant = 0;
  Value::Dict sizes;
  Triple low{}, high{};
  std::array<double, 4> foot{};
  std::vector<double> levels;                     // flat tops, 7 numbers each
  std::vector<std::string> materials;             // how each is made
  int shape = 0;                                  // its number in fast.c
};

/** Labels that can stand in for each other: family, then name and whether it was drawn for that. */
using Prints = std::vector<std::pair<std::string, std::vector<std::pair<std::string, bool>>>>;

class Parts {
public:
  explicit Parts(const std::string& folder) : Parts(folder, Reading(folder)) {}
  int count(const std::string& name) const;       // how many shapes something comes in
  const Part& of(const std::string& name, int variant, const Value::Dict& sizes = {}) const;
  const Prints& prints() const { return labels; }
private:
  Parts(const std::string& folder, const Reading& meanwhile);
  Mapped tri, node;
  std::vector<Part> parts;
  std::map<std::string, std::size_t> number;
  std::map<std::string, int> counts;
  Prints labels;
};

}  // namespace maker
