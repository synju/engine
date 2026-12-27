#include "looks.h"

#include "dice.h"

namespace maker {
namespace {

using List = Value::List;
using Dict = Value::Dict;

const List& listOf(const Value& v) { if (!v.list()) throw std::runtime_error("a list was expected: " + v.json()); return *v.list(); }
const std::string& textOf(const Value& v) { if (!v.text()) throw std::runtime_error("a name was expected: " + v.json()); return *v.text(); }
bool starts(const std::string& text, std::string_view with) { return text.starts_with(with); }

/** What there is to choose from, the same as at the top of looks.py in the asset library. */
const Dict& tables() {
  static const Value all = readJson(
#include "looks.inc"
  );
  return *all.dict();
}
const Value& table(const char* name) { const Value* v = find(tables(), name); if (!v) throw std::runtime_error(std::string("no such table: ") + name); return *v; }

/** How a material is made. */
struct Recipe {
  std::string kind;
  List args;
  Dict settings;

  explicit Recipe(std::string kind_, List args_ = {}, Dict settings_ = {}) : kind(std::move(kind_)), args(std::move(args_)), settings(std::move(settings_)) {}
  static Recipe read(const std::string& text) {
    const Value all = readJson(text);
    const auto& three = listOf(all);
    if (three.size() != 3 || !three[2].dict()) throw std::runtime_error("not how a material is made: " + text);
    return Recipe(textOf(three[0]), listOf(three[1]), *three[2].dict());
  }
  std::string write() const { return Value(List{kind, args, settings}).json(); }

  std::string name() const { return !args.empty() && args[0].text() ? *args[0].text() : ""; }
  std::string family() const { const Value* v = find(settings, "family"); return v && v->text() ? *v->text() : ""; }
  double get(const char* key, double otherwise) const { const Value* v = find(settings, key); return v ? v->number() : otherwise; }
  /** As it is written there, a whole number too. */
  Value keep(const char* key, double otherwise) const { const Value* v = find(settings, key); return v ? *v : Value(otherwise); }
};

Recipe scanned(const Value& one, const std::string& family) {
  const auto& three = listOf(one);
  Dict settings = {{"family", family}};
  for (const auto& [key, v] : *three[2].dict()) set(settings, key, v);
  return Recipe("scan", {three[0], three[1]}, settings);
}
const List& familyOf(std::string_view name) {
  const Value* found = find(*table("FAMILIES").dict(), name);
  if (!found) throw std::runtime_error("no such family: " + std::string(name));
  return listOf(*found);
}

// ---------------------------------------------------------------- colours, worked out as Python does

Triple numbers(const Value& colour) { const auto& l = listOf(colour); return {l.at(0).number(), l.at(1).number(), l.at(2).number()}; }

Triple toHsv(const Triple& c) {
  const auto [r, g, b] = c;
  const double most = std::max({r, g, b}), low = std::min({r, g, b}), range = most - low;
  if (low == most) return {0, 0, most};
  const double rc = (most - r) / range, gc = (most - g) / range, bc = (most - b) / range;
  const double h = r == most ? bc - gc : g == most ? 2.0 + rc - bc : 4.0 + gc - rc;
  return {rest(h / 6.0, 1.0), range / most, most};
}

Triple toRgb(double h, double s, double v) {
  if (s == 0) return {v, v, v};
  const int i = static_cast<int>(h * 6.0);
  const double f = h * 6.0 - i, p = v * (1.0 - s), q = v * (1.0 - s * f), t = v * (1.0 - s * (1.0 - f));
  switch (i % 6) {
    case 0: return {v, t, p};
    case 1: return {q, v, p};
    case 2: return {p, v, t};
    case 3: return {p, q, v};
    case 4: return {t, p, v};
    default: return {v, p, q};
  }
}

// ---------------------------------------------------------------- swapping

Recipe carPaint(const Recipe& old, Dice& dice) {
  const auto& cars = listOf(table("CARS"));
  std::vector<double> often;
  for (const auto& one : cars) often.push_back(listOf(one)[1].number());
  const auto& [colour, _, metal] = [&] { const auto& one = listOf(cars[static_cast<std::size_t>(dice.weighted(often))]); return std::tuple(one[0], one[1], one[2]); }();
  if (old.kind != "paint") return Recipe("plain", {old.args[0], colour, 0.18, metal}, {{"coat", 1.0}});
  const Triple c = numbers(colour);               // sun and years took the shine off
  const double grey = sum(c, [](double x) { return x; }) / 3;
  Triple dull{};
  for (std::size_t n = 0; n < 3; n++) dull[n] = rounded(0.8 * c[n] + 0.2 * grey + 0.02, 3);
  Recipe made = old;
  if (made.args.size() < 2) throw std::runtime_error("a paint without a colour");
  made.args[1] = dull;
  return made;
}

Recipe painted(const Recipe& old, Dice& dice) {
  if (old.get("under_metal", 0.7) != 0 && dice.random() < 0.12) {
    const auto& all = familyOf("sheet metal");
    return scanned(dice.choice(List(all.begin() + 2, all.begin() + 5)), "sheet metal");
  }
  Triple shade = numbers(dice.choice(listOf(table("PAINTS"))));
  for (double& c : shade) c = rounded(std::min(c * dice.choice({0.8, 1.0, 1.25}), 0.8), 3);
  const double rough = dice.choice({0.3, 0.4, 0.5}), wear = dice.choice({0.25, 0.6, 0.9, 1.2});
  Dict keep;
  for (const char* key : {"under", "under_metal"}) if (const Value* v = find(old.settings, key)) keep.emplace_back(key, *v);
  return Recipe("paint", {"paint swap", shade, rough, wear}, keep);
}

/** Another label of the same family. */
Recipe printed(const Recipe& old, Dice& dice, const Prints& prints) {
  const auto name = old.name();
  for (const auto& [family, names] : prints) {
    if (std::none_of(names.begin(), names.end(), [&](const auto& one) { return one.first == name; })) continue;
    std::vector<std::string> drawn;
    for (const auto& [one, own] : names) if (own) drawn.push_back(one);
    drawn = sorted(drawn);
    drawn.push_back(name);
    const auto other = dice.choice(drawn);
    const bool own = std::any_of(names.begin(), names.end(), [&](const auto& one) { return one.first == other && one.second; });
    return own ? Recipe("art", {other, ""}) : old;                         // else one of the standard ones, drawn by its model
  }
  return old;
}

/** As green as before, a little darker, lighter or yellower; petals may be another colour. */
Recipe leafy(const Recipe& old, Dice& dice) {
  const bool leaf = starts(old.name(), "leaf");
  const double turn = leaf ? dice.choice({-0.022, 0.0, 0.025}) : dice.choice({0.0, 0.0, 0.06, -0.08, 0.5, 0.75}), light = dice.choice({0.78, 1.0, 1.25});
  const auto other = [&](const Value& colour) {
    const auto [h, s, v] = toHsv(numbers(colour));
    Triple made = toRgb(rest(h + turn, 1), std::min(s * 0.95, 1.0), std::min(v * (leaf ? light : 1), 0.85));
    for (double& c : made) c = rounded(c, 4);
    return made;
  };
  return Recipe("leaf", {old.args.at(0), other(old.args.at(1)), other(old.args.at(2))}, old.settings);
}

Recipe plainly(const Recipe& old, Dice& dice) {
  const auto name = old.name();
  const Value* glow = find(old.settings, "glow");
  if (glow && glow->yes()) return old;
  for (const auto& word : listOf(table("STAY"))) if (starts(name, *word.text())) return old;
  const Value rough = old.args.size() > 2 ? old.args[2] : old.keep("rough", 0.5), metal = old.args.size() > 3 ? old.args[3] : old.keep("metal", 0.0);
  const Value bump = old.keep("bump", 0.0), grain = old.keep("grain", 300.0);
  if (metal.number() > 0.5) {
    if (dice.random() < 0.7) return old;
    const Value one = dice.choice(listOf(table("METALS")));
    return Recipe("plain", {listOf(one)[0], listOf(one)[1], listOf(one)[2], 1.0});
  }
  if (name == "bin bag") return Recipe("plain", {name, dice.choice(listOf(table("BAGS"))), rough, 0.0}, {{"bump", bump}, {"grain", grain}});
  const double vivid = toHsv(numbers(old.args.at(1)))[1];
  return Recipe("plain", {"plastic swap", dice.choice(listOf(table(vivid > 0.35 ? "PLASTICS" : "NEUTRALS"))), rough, 0.0}, {{"bump", bump}, {"grain", grain}, {"coat", old.keep("coat", 0.0)}});
}

/** Something alike, made in the same way. */
Recipe swapped(const Recipe& old, Dice& dice, const Prints& prints) {
  const auto name = old.name(), own = old.family();
  if (starts(name, "car paint")) return carPaint(old, dice);
  if (starts(own, "cabin leather")) {             // the same choice for the plain and the pierced
    Recipe made = old;
    made.kind = "scan";
    set(made.settings, "tint", Dice(std::to_string(dice.words()[0]) + " leather").choice(listOf(table("LEATHERS"))));
    return made;
  }
  for (const char* word : {"cabin top", "cabin plastic", "cabin carpet", "cabin rubber", "cabin seat side"}) if (own == word) return old;
  if (old.kind == "scan") {
    const Value* known = find(*table("KIND").dict(), name);
    const auto family = !own.empty() ? own : known ? *known->text() : "";
    return family.empty() ? old : scanned(dice.choice(familyOf(family)), family);
  }
  if (old.kind == "paint") return painted(old, dice);
  if (old.kind == "cardboard") return Recipe("cardboard", {dice.choice({0.8, 0.95, 1.1, 1.25})});
  if (old.kind == "art") return printed(old, dice, prints);
  if (old.kind == "leaf") return leafy(old, dice);
  if (old.kind == "glass") {
    if (name != "brown glass" && name != "blue liquid" && name != "clear plastic") return old;
    const auto tint = dice.choice({Triple{0.42, 0.16, 0.03}, Triple{0.1, 0.42, 0.14}, Triple{0.95, 0.98, 0.96}, Triple{0.2, 0.5, 0.8}, Triple{0.85, 0.5, 0.12}, Triple{0.7, 0.2, 0.3}});
    return Recipe("glass", {"swapped glass", tint}, {{"rough", old.keep("rough", 0.0)}});
  }
  return plainly(old, dice);
}

/** Dust and mud on some cars, sun and rust on some; a car and its windows alike when they have the same look. Not on what is inside. */
void road(std::vector<Recipe>& all, Dice dice) {
  double grime = dice.choices({0.0, 0.3, 0.65, 1.1}, {34, 32, 22, 12}), age = dice.choices({0.0, 0.35, 0.8}, {56, 28, 16});
  if (std::any_of(all.begin(), all.end(), [](const Recipe& one) { return one.name() == "car paint worn"; })) { grime = std::max(grime, 0.75); age = std::max(age, 0.7); }
  if (grime == 0 && age == 0) return;
  for (auto& one : all) if ((one.kind == "plain" || one.kind == "paint" || one.kind == "glass" || one.kind == "scan") && !starts(one.name(), "cabin") && !starts(one.family(), "cabin")) {
    set(one.settings, "grime", grime);
    set(one.settings, "age", age);
  }
}

/** Turns what glows on or off, or changes its colour and strength. */
void lit(Recipe& one, const Lamp& lamp) {
  const Value* glow = find(one.settings, "glow");
  if (one.kind != "plain" || !glow || !glow->yes()) return;
  if (lamp.on) {
    one.args.at(0) = one.name() + " lit";
    if (lamp.colour.yes()) one.args.at(1) = lamp.colour;
    if (lamp.power != 1) set(one.settings, "glow", glow->number() * lamp.power);
  } else {
    one.args.at(0) = one.name() + " off";
    one.args.at(1) = Triple{0.62, 0.61, 0.57};
    std::erase_if(one.settings, [](const auto& s) { return s.first == "glow"; });
  }
}

}  // namespace

std::vector<std::string> dressed(const std::string& name, int variant, const std::vector<std::string>& recipes, std::int64_t look, const std::optional<Lamp>& lamp, const Prints& prints) {
  std::vector<Recipe> all;
  for (const auto& one : recipes) all.push_back(Recipe::read(one));
  if (look) {
    const std::string seed = "look " + name + " " + std::to_string(variant) + " " + std::to_string(look);
    const bool inParts = name == "Door" || name == "Window" || name == "Roll-up door";
    Dice dice(seed);
    for (std::size_t n = 0; n < all.size(); n++) {
      if (inParts) dice = Dice(seed + " " + recipes[n]);                   // the same for its frame and what opens in it
      all[n] = swapped(all[n], dice, prints);
    }
    if (name == "Car" || name == "Car windows") road(all, Dice("road " + std::to_string(look)));
  }
  std::vector<std::string> out;
  for (auto& one : all) {
    if (lamp) lit(one, *lamp);
    out.push_back(one.write());
  }
  return out;
}

}  // namespace maker
