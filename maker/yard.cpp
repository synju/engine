#include "yard.h"

namespace maker {
namespace {

/** Where something goes on that wall. It hangs with its back to it. */
Place placeOn(const Face& face, double along, double z, double out = 0) {
  const auto n = static_cast<std::size_t>(face.side);
  const int c = std::array{-1, 0, 1, 0}[n], s = std::array{0, 1, 0, -1}[n];
  const double line = face.line + face.way * out;
  const bool level = face.side % 2 == 0;
  return {double(c), double(-s), 0, level ? along : line, double(s), double(c), 0, level ? line : along, 0, 0, 1, z};
}

struct Shade { int variant; std::int64_t look; };

/** Over a window or the roll-up door, if it fits under the roof. */
bool awning(Room& room, Face& face, double middle, double top, double wide, const Shade& kind) {
  const double out = room.dice.uniform(0.75, 1.2), drop = room.dice.uniform(0.26, 0.36), z = std::min(top + 0.42, room.high - 0.2);
  Face bare = face;
  bare.holes.clear();
  if (z - drop < top + 0.02 || !freeOn(bare, middle - wide / 2, middle + wide / 2, top + 0.02, z + 0.06)) return false;
  face.taken.push_back({middle - wide / 2, middle + wide / 2, top + 0.02, z + 0.06});
  room.cutToSize("Awning", kind.variant, kind.look, placeOn(face, middle, z), {{"width", rounded(wide, 4)}, {"out", rounded(out, 4)}, {"drop", rounded(drop, 4)}});
  return true;
}

}  // namespace

Spot spanOn(const Face& face, double along, double low, double high) {
  return face.side == 0 || face.side == 3 ? Spot{along - high, along - low} : Spot{along + low, along + high};
}

bool freeOn(const Face& face, double a, double b, double low, double high, double gap) {
  if (a < face.ends[0] + (face.inner[0] ? 0.6 : 0.15) || b > face.ends[1] - (face.inner[1] ? 0.6 : 0.15)) return false;
  for (const auto& h : face.holes) {
    const bool window = h.what == What::Window, swings = window && (h.which == 0 || h.which == 2) && h.much != 0;
    const double side = swings ? 0.75 : 0.2, over = swings ? 0.75 : 0.3, under = swings ? 0.75 : 0.2;
    if (a < h.middle + h.wide / 2 + side && b > h.middle - h.wide / 2 - side && low < h.low + h.tall + over && high > (window ? h.low - under : 0)) return false;
  }
  return std::all_of(face.taken.begin(), face.taken.end(), [&](const auto& t) { return b < t[0] - gap || a > t[1] + gap || high < t[2] - gap || low > t[3] + gap; });
}

bool hangOn(Room& room, Face& face, const std::string& name, double along, double z, const Hung& how) {
  const int v = how.variant ? *how.variant : room.pick(name);
  const Part& part = room.partOf(name, v);
  const auto [a, b] = spanOn(face, along, part.low[0], part.high[0]);
  const double low = how.standing ? 0.0 : z + part.low[2], high = how.standing ? part.high[2] : z + part.high[2];
  if (!how.must && (high > room.high - 0.12 || low < -0.02 || !freeOn(face, a, b, low, high))) return false;
  face.taken.push_back({a, b, low, high});
  room.putAt(room.make(name, v), placeOn(face, along, how.standing ? -0.0115 + how.lift : z, how.standing ? std::max(part.high[1], 0.0) + 0.02 : 0.0));
  return true;
}

bool somewhere(Room& room, const std::vector<Face*>& faces, const std::string& name, double low, double high, const Hung& how, int tries) {
  constexpr std::array<Spot, 5> VENTS = {{{1.9, 2.2}, {1.8, 2.2}, {1.5, 2.0}, {0.35, 0.5}, {1.2, 1.5}}};      // how high each kind of vent sits
  const int v = how.variant ? *how.variant : room.pick(name);
  if (name == "Outside vent") { low = VENTS.at(static_cast<std::size_t>(v))[0]; high = VENTS.at(static_cast<std::size_t>(v))[1]; }
  std::vector<double> long_;
  for (const Face* f : faces) long_.push_back(f->ends[1] - f->ends[0]);
  for (int k = 0; k < tries; k++) {
    Face& face = *faces[static_cast<std::size_t>(room.dice.weighted(long_))];
    const double along = room.dice.uniform(face.ends[0], face.ends[1]), z = room.dice.uniform(low, high);
    if (hangOn(room, face, name, along, z, {v, how.standing})) return true;
  }
  return false;
}

void dressWalls(Room& room, std::vector<Face>& faces, const std::vector<std::pair<std::size_t, double>>& pipes) {
  Dice& dice = room.dice;
  std::optional<Shade> shade, shutters;           // one kind on the whole building, all in the same colour
  const auto kindOf = [&](const char* name) { const int v = room.pick(name); return Shade{v, room.newLook()}; };
  if (dice.random() < 0.35) shade = kindOf("Awning");
  for (auto& face : faces) {                      // first what belongs to a door or window
    const auto holes = face.holes;
    for (const auto& [middle, z, wide, tall, what, v, much] : holes) {
      bool covered = shade && what != What::Door && wide > 0.85 && !(what == What::Window && much != 0) && dice.random() < 0.7 && awning(room, face, middle, z + tall, wide + 0.3, *shade);
      if (what == What::Door) {
        hangOn(room, face, "Doorstep", middle, 0, {{}, false, true});
        covered = dice.random() < 0.65 && hangOn(room, face, "Canopy", middle, tall + 0.24, {{}, false, true});
        const int way = dice.choice({-1, 1});
        const double near = wide / 2 + 0.36;
        if (!covered) hangOn(room, face, "Outside lamp", middle, tall + 0.42, {dice.choice({0, 1, 2, 3}), false, true});
        else hangOn(room, face, "Outside lamp", middle - way * near, 1.95, {dice.choice({0, 3, 4})});
        hangOn(room, face, "House number", middle + way * near, 1.75);
        hangOn(room, face, "Letter box", middle + way * (near + 0.05), 1.3);
        if (dice.random() < 0.6) hangOn(room, face, "Bench", middle - way * (near + dice.uniform(0.6, 0.9)), 0, {{}, true});
      } else if (what == What::RollUp) {
        hangOn(room, face, "Drain", middle, 0, {{}, true, true, 0.011});      // the ground has no hole for it
        if (room.high > 2.75 && !covered)
          for (const double off : dice.random() < 0.4 ? std::vector<double>{-0.7, 0.7} : std::vector<double>{0}) hangOn(room, face, "Outside lamp", middle + off, tall + 0.36, {dice.choice({1, 2}), false, true});
        hangOn(room, face, "Wall sign", middle + dice.choice({-1, 1}) * (wide / 2 + 0.45), 1.75, {2});
      } else if (!((v == 0 || v == 2) && much != 0) && dice.random() < 0.5 && wide < 1.6) {
        const double leaf = wide / 2 + 0.1;       // shutters, if they fit on both sides
        std::vector<std::array<double, 4>> rows;
        for (const int s : {-1, 1}) rows.push_back({middle + s * wide / 2 + std::min(0.0, s * leaf), middle + s * wide / 2 + std::max(0.0, s * leaf), z, z + tall});
        Face others = face;
        std::erase_if(others.holes, [at = middle](const Face::Out& h) { return h.middle == at; });
        if (!std::all_of(rows.begin(), rows.end(), [&](const auto& r) { return freeOn(others, r[0], r[1], r[2], r[3]); })) continue;
        append(face.taken, rows);
        if (!shutters) shutters = kindOf("Shutters");
        room.cutToSize("Shutters", shutters->variant, shutters->look, placeOn(face, middle, z), {{"width", wide}, {"height", tall}});
      }
    }
  }
  for (const auto& [n, along] : pipes) {          // a barrel catches the rain
    if (dice.random() >= 0.35) continue;
    Face& face = faces[n];
    auto kept = face.taken;
    std::erase_if(face.taken, [](const auto& t) { return t[3] >= 9; });    // its own pipe may run behind it
    hangOn(room, face, "Water butt", along + dice.choice({-1, 1}) * 0.42, 0, {{}, true});
    const auto old = kept;
    for (const auto& t : face.taken) if (std::find(old.begin(), old.end(), t) == old.end()) kept.push_back(t);
    face.taken = std::move(kept);
  }

  const double all = sum(faces, [](const Face& f) { return f.ends[1] - f.ends[0]; });
  const auto many = [&](double each) { return static_cast<int>(whole(all / each + dice.uniform(-0.5, 0.5))); };      // one for so many metres of wall
  struct Wished { const char* name; double low, high; int many; };
  const std::vector<Wished> wishes = {{"Meter box", 1.25, 1.35, 1}, {"Air conditioner", 0.9, 1.9, dice.choice({0, 1, 1, 2})}, {"Outside vent", 0.35, 2.3, many(6)},
    {"Hose", 0.95, 1.1, dice.choice({0, 1, 1})}, {"Wall sign", 1.7, 2.1, dice.choice({1, 1, 2})}, {"Wall cable", 1.1, 1.7, many(9)}, {"Alarm", 2.1, 2.4, dice.choice({1, 2, 2})},
    {"Satellite dish", 1.8, 2.2, dice.choice({0, 1})}, {"Garden tools", 1.35, 1.45, dice.choice({0, 1, 1})}, {"Outside lamp", 1.9, 2.2, many(12)}};
  const std::vector<Wished> stand = {{"Wheelie bin", 0, 0, dice.choice({1, 1, 2, 3})}, {"Leaning things", 0, 0, many(8)}, {"Gas bottles", 0, 0, dice.choice({0, 1, 1})}, {"Firewood", 0, 0, dice.choice({0, 1})},
    {"Bench", 0, 0, dice.choice({0, 1})}, {"Ladder", 0, 0, dice.choice({0, 1})}, {"Crate", 0, 0, dice.choice({0, 1, 2})}, {"Bucket", 0, 0, dice.choice({0, 1, 1})}};
  std::vector<Face*> on;
  for (auto& f : faces) on.push_back(&f);
  for (const auto& one : stand) for (int k = 0; k < one.many; k++) {       // the large ones first
    const std::string name = one.name;
    std::optional<int> v;
    if (name == "Ladder") v = dice.choice({2, 3, 4});
    else if (name == "Crate") v = dice.choice({1, 3, 7});
    somewhere(room, on, name, 0, 0, {v, true});
  }
  for (const auto& one : wishes) for (int k = 0; k < one.many; k++) somewhere(room, on, one.name, one.low, one.high);
  for (auto& face : faces) for (int k = 0; k < 12; k++) {                  // and no long wall stays empty
    std::vector<double> spots = {face.ends[0], face.ends[1]};
    for (const auto& t : face.taken) { spots.push_back(t[0]); spots.push_back(t[1]); }
    for (const auto& h : face.holes) for (const int s : {-1, 1}) spots.push_back(h.middle + s * h.wide / 2);
    spots = sorted(spots);
    Spot most{-1e9, 0};
    for (std::size_t n = 0; n + 1 < spots.size(); n++) most = std::max(most, Spot{spots[n + 1] - spots[n], spots[n]});
    if (most[0] < 1.7) break;
    struct Filler { const char* name; double z; bool standing; };
    const auto one = dice.choice({Filler{"Leaning things", 0, true}, Filler{"Wall cable", 1.4, false}, Filler{"Wall sign", 1.8, false}, Filler{"Firewood", 0, true}, Filler{"Air conditioner", 1.5, false}});
    hangOn(room, face, one.name, most[1] + most[0] * dice.uniform(0.4, 0.6), one.z, {{}, one.standing});
  }
}

}  // namespace maker
