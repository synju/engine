// The materials of a room, each with a number, in words the viewer understands.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "fine.h"
#include "value.h"

namespace maker {

struct Material {
  Value::Dict words;
  bool scan = false, glass = false, leaf = false, petal = false, art = false, glows = false;
  const Value* word(const char* name) const { const Value* v = find(words, name); return v && !v->none() ? v : nullptr; }
  double number(const char* name, double other) const { const Value* v = word(name); return v ? v->number() : other; }
  Triple three(const char* name, const Triple& other) const;
};

class Materials {
public:
  /** The number of it. recipe: as in recipes.h. lamp: the kind of lamp it is a part of, as each can be on or off; else empty. */
  std::int32_t number(const std::string& recipe, const std::string& lamp = "");
  /** One that is only known by its words, as those of the drone. */
  std::int32_t add(Value::Dict words);
  std::vector<Material> all;
  std::vector<std::string> art;                   // the names of the pictures drawn for them
private:
  std::map<std::string, std::int32_t> numbers;
};
/** The name of a picture as a file. */
std::string fileOf(const std::string& picture);

/** What a material gives back of the light on it, all in all. */
Triple colourOf(const Material& one, const Fine& fine);

}  // namespace maker
