// How a material is made, as text: ["paint", ["door blue", [...], 0.45], {"under_metal": 0}]. The same words as kit.py uses.
#pragma once

#include <string>

#include "sums.h"
#include "value.h"

namespace maker {

struct Recipe {
  std::string text;
  std::string key;                                // the same for two that make the same thing, whether 1 or 1.0 was written
};
Recipe recipeOf(const Value& made);
Recipe recipeOf(const std::string& text);

inline Recipe made(const char* kind, Value::List what, Value::Dict more) { return recipeOf(Value(Value::List{kind, std::move(what), std::move(more)})); }
inline Recipe scan(Value::List what, Value::Dict more = {}) { return made("scan", std::move(what), std::move(more)); }
inline Recipe plain(Value::List what, Value::Dict more = {}) { return made("plain", std::move(what), std::move(more)); }
inline Recipe paint(Value::List what, Value::Dict more = {}) { return made("paint", std::move(what), std::move(more)); }
inline Recipe glass(Value::List what, Value::Dict more = {}) { return made("glass", std::move(what), std::move(more)); }

inline Recipe steel() { return plain({"steel", Triple{0.56, 0.57, 0.58}, 0.30, 1.0}); }
inline Recipe darkSteel() { return plain({"dark steel", Triple{0.16, 0.16, 0.17}, 0.42, 1.0}); }
inline Recipe blackPlastic() { return plain({"black plastic", Triple{0.018, 0.018, 0.02}, 0.45}, {{"bump", 0.12}}); }
inline Recipe whitePlastic() { return plain({"white plastic", Triple{0.74, 0.73, 0.69}, 0.38}); }
inline Recipe pine() { return scan({"plywood", 0.7}, {{"value", 1.35}}); }
inline Recipe oak() { return scan({"wood_table_worn", 0.9}, {{"value", 1.5}}); }
inline Recipe oldWood() { return scan({"rough_wood", 0.8}, {{"turn", true}}); }
inline Recipe darkHole() { return plain({"dark hole", Triple{0.008, 0.008, 0.008}, 0.9}); }
/** Paint on wood: what is under it shows where it wears off. */
inline Recipe woodPaint(const char* name, const Triple& colour, double rough, double wear) {
  return paint({name, colour, rough, wear}, {{"under", Triple{0.32, 0.21, 0.12}}, {"under_metal", 0}});
}
/** The walls of a room, by number. */
Recipe wallSurface(int kind);

}  // namespace maker
