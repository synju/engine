#include "plots.h"

#include "yard.h"

namespace maker {
namespace {
constexpr double SMALLEST = 15.0, LARGEST = 30.0; // metres along a side
}

Value shapeValue(const RoofShape& s) { return Value::List{nameOf(s.kind), s.slope, s.low, s.high}; }
Value edgesValue(const std::vector<Edge>& edges) {
  Value::List out;
  for (const auto& e : edges) out.push_back(Value::List{e.side, e.line, e.a, e.b, e.moreA, e.moreB});
  return out;
}

Box footOf(const Part& part, double turn) {
  const double a = radians(turn), c = std::cos(a), s = std::sin(a);
  Box out = {1e9, 1e9, -1e9, -1e9};
  for (const double x : {part.low[0], part.high[0]}) for (const double y : {part.low[1], part.high[1]}) {
    const Spot at = {c * x - s * y, s * x + c * y};
    for (std::size_t n = 0; n < 2; n++) { out[n] = std::min(out[n], at[n]); out[n + 2] = std::max(out[n + 2], at[n]); }
  }
  return out;
}

/** Sometimes a garage against one of the walls, before anything is put on them. Only against high walls: its roof stays under theirs. */
std::optional<Annex> chooseAnnex(Room& room, std::vector<Face>& faces) {
  Dice& dice = room.dice;
  if (room.high < 3 || dice.random() > 0.65) return {};
  const Face* door = nullptr;
  for (const auto& f : faces) for (const auto& h : f.holes) if (!door && h.what == What::Door) door = &f;
  if (!door) throw std::runtime_error("no door in the outer walls");
  const int doorSide = door->side;
  const double wide = dice.uniform(3.3, 3.9), deep = dice.uniform(5.5, 6.3);
  Box all = {1e9, 1e9, -1e9, -1e9};
  for (const auto& f : faces) for (std::size_t n = 0; n < 2; n++)
    for (const double v : static_cast<std::size_t>(f.side % 2) == n ? Spot{f.ends} : Spot{f.line, f.line}) { all[n] = std::min(all[n], v); all[n + 2] = std::max(all[n + 2], v); }
  struct Option { Annex annex; double a, b; };
  std::vector<Option> options;
  for (std::size_t i = 0; i < faces.size(); i++) {
    const Face& f = faces[i];
    const int n = f.side % 2;
    if (f.side == doorSide || f.inner[0] || f.inner[1] || std::fabs(f.line - all[static_cast<std::size_t>(3 - f.side)]) > 0.01) continue;      // not where the door is, and only on the outside of the whole
    for (const int front : {n == 0 ? 1 : 0, n == 0 ? 3 : 2}) {
      if (doorSide == (front + 2) % 4 && dice.random() < 0.7) continue;
      for (int k = 0; k < 6; k++) {               // its front a little behind that of the building, or before it
        const int out = front < 2 ? 1 : -1;
        const double edge = f.ends[out > 0 ? 1 : 0] + out * dice.uniform(-1.2, 1.4), other = edge - out * deep, a = std::min(edge, other), b = std::max(edge, other);
        const double shared = std::min(b, f.ends[1]) - std::max(a, f.ends[0]);
        if (shared < 2.5 || std::any_of(f.holes.begin(), f.holes.end(), [&](const auto& h) { return h.middle + h.wide / 2 + 0.9 > a && h.middle - h.wide / 2 - 0.9 < b; })) continue;
        const double p = f.line + f.way * 0.004, q = f.line + f.way * wide, near = std::min(p, q), far = std::max(p, q);
        options.push_back({{i, front, n == 0 ? Box{a, near, b, far} : Box{near, a, far, b}}, a, b});
      }
    }
  }
  if (options.empty()) return {};
  const auto one = dice.choice(options);
  faces[one.annex.face].taken.push_back({one.a - 0.15, one.b + 0.15, 0, 9});
  return one.annex;
}

Plot::Plot(Room& room_, std::vector<Face>& faces, const std::vector<Box>& rooms_, const std::optional<Annex>& annex) : room(room_), dice(room_.dice) {
  const Face *bigFace = nullptr, *doorFace = nullptr;
  const Face::Out *bigHole = nullptr, *doorHole = nullptr;
  for (const auto& f : faces) for (const auto& h : f.holes) {
    if (!doorFace && h.what == What::Door) { doorFace = &f; doorHole = &h; }
    if (!bigFace && h.what == What::RollUp) { bigFace = &f; bigHole = &h; }
  }
  if (!doorFace) throw std::runtime_error("no door in the outer walls");
  const bool own = !annex && dice.random() < (bigFace ? 0.3 : 0.45);       // a garage on its own
  drive = annex || own || dice.random() < (bigFace ? 0.85 : 0.35);
  const Face* front = drive && !own && bigFace ? bigFace : doorFace;
  quarters = quarter(2 - (annex ? annex->front : front->side));
  house = inward({-room.wide / 2 - FACE, -room.deep / 2 - FACE, room.wide / 2 + FACE, room.deep / 2 + FACE});
  if (bigFace) big = wayOut(*bigFace, *bigHole);
  doorOut = wayOut(*doorFace, *doorHole);
  for (const auto& r : rooms_) rooms.push_back(inward(r));
  taken = outline(rooms, FACE + 1.05).parts;      // the metre in front of the walls is for what yard.cpp puts there
  margin = taken;
  built = {house};                                // what stands on the plot
  if (annex) {
    garage = Garage{inward(annex->box), 1, true};
    const Box& g = garage->box;
    built.push_back(g);
    house = {std::min(house[0], g[0]), std::min(house[1], g[1]), std::max(house[2], g[2]), std::max(house[3], g[3])};
    big.reset();                                  // the driveway goes to the garage
  }
  much = (room.wish.clutter == "tidy" ? 0.4 : room.wish.clutter == "messy" ? 1.6 : 1.0) * dice.uniform(0.6, 1.3);
  chooseGarden();
  size(own);
  gatePlace();
  edges();
  grounds(faces);
  garageAndInside();
  cars();
  shedAndInside();
  seats();
  posts();
  power(faces);
  trees();
  things();
  plant(faces);
  const Box all = room.plot = outward(box);
  room.reach = {std::max(-all[0], all[2]) + 1.5, std::max(-all[1], all[3]) + 1.5, std::max(room.top, 4.5) + 3.5};      // how far a camera can go
}

Plot::Exit Plot::wayOut(const Face& face, const Face::Out& hole) const {
  return {(face.side + quarters) % 4, turned(along(face.side, face.line, hole.middle), -quarters), hole.wide};
}

Place Plot::matrix(double x, double y, double z, double turn, const Triple& scale, double lean) const {
  const double a = radians(turn + 90 * quarters), b = radians(lean), c = std::cos(a), s = std::sin(a), cb = std::cos(b), sb = std::sin(b);
  const Spot at = turned({x, y}, quarters);
  return {c * scale[0], -s * cb * scale[1], s * sb * scale[2], at[0], s * scale[0], c * cb * scale[1], -c * sb * scale[2], at[1], 0 * scale[0], sb * scale[1], cb * scale[2], z};
}

/** own: with a garage on its own, beside the building. */
void Plot::size(bool own) {
  const auto [a, b, c, d] = house;
  std::array<double, 4> space{};                  // left, front, right, back
  for (double& one : space) {
    const Spot range = dice.choice({Spot{1.7, 2.6}, Spot{3, 5.5}, Spot{3, 5.5}, Spot{5.5, 9}});
    one = dice.uniform(range[0], range[1]);
  }
  space[1] = drive ? dice.uniform(6.5, 12.5) : dice.uniform(4, 10);
  const std::size_t n = std::array<std::size_t, 4>{3, 2, 1, 0}[static_cast<std::size_t>(doorOut->side)];
  space[n] = std::max(space[n], 3.2);
  if (garage) space[1] = std::max(space[1], 6.0); // and more of the driveway than one car long
  if (own) {
    const bool two = dice.random() < 0.55;
    const double across = two ? dice.uniform(6.0, 6.7) : dice.uniform(3.3, 3.9), deep = dice.uniform(5.6, 6.4), gap = dice.uniform(2.2, 3.4);
    std::vector<std::size_t> sides;
    for (const std::size_t side : {std::size_t{0}, std::size_t{2}}) if (n != side) sides.push_back(side);
    const std::size_t side = dice.choice(sides);
    const double back = std::max(d - b - deep, 0.0), start = dice.random() < 0.75 ? b + dice.uniform(0, back) : b + back;
    space[side] = std::max(gap + across + dice.uniform(0.75, 1.8), space[side] < 8 ? space[side] : 0);
    space[3] = std::max(space[3], start + deep + 0.8 - d);
    const double left = LARGEST - (c - a) - space[side];
    space[2 - side] = std::min(space[2 - side], left);
    if (left >= 1.7 && space[1] + space[3] + d - b <= LARGEST) {
      const double x = side == 2 ? c + gap : a - gap - across;
      garage = Garage{{x, start, x + across, start + deep}, 1 + two, false};
      built.push_back(garage->box);
      big.reset();
    }
  }
  struct Pair { std::size_t low, high; double length; };
  for (const auto& [p, q, length_] : {Pair{0, 2, c - a}, Pair{1, 3, d - b}}) {
    const double less = SMALLEST - length_ - space[p] - space[q];
    if (less > 0) {
      const double part = dice.uniform(0.3, 0.9);
      space[p] += less * part;
      space[q] += less * (1 - part);
    }
    const double over = space[p] + space[q] + length_ - LARGEST;
    if (over > 0) space[space[p] > space[q] ? p : q] -= over;
  }
  box = {a - space[0], b - space[1], c + space[2], d + space[3]};
}

void Plot::gatePlace() {
  const double x0 = box[0], y0 = box[1], x1 = box[2];
  wide = drive ? 2 * LEAF + 0.1 : dice.uniform(1.05, 1.3);
  const double reach = wide / 2 + 0.7;
  double x;
  if (garage) x = (garage->box[0] + garage->box[2]) / 2;
  else if (drive && big && big->side == 2) x = big->at[0];
  else if (drive) x = dice.uniform(x0 + reach, x1 - reach);                // beside the building, to park there
  else x = doorOut->at[0] + dice.uniform(-4, 4);
  gate = std::min(std::max(x, x0 + reach), x1 - reach);
  taken.push_back({gate - wide / 2 - 0.2, y0, gate + wide / 2 + 0.2, y0 + 2.2});
}

// ---------------------------------------------------------------- what stands about

bool Plot::isFree(const Box& b, double inset, const std::vector<Box>& among) const {
  return b[0] > box[0] + inset && b[1] > box[1] + inset && b[2] < box[2] - inset && b[3] < box[3] - inset
    && std::none_of(among.begin(), among.end(), [&](const Box& t) { return b[0] < t[2] && b[2] > t[0] && b[1] < t[3] && b[3] > t[1]; });
}

/** Puts it on the ground. near: how often it is along an edge. flat: it lies under everything else. by: a place it should be
 *  close to. stray: it may stand on the driveway too, but never where one walks. */
bool Plot::standOn(const std::string& name, const Standing& how) {
  struct Best { double far, x, y, turn; Box box; };
  std::optional<Best> best;
  const auto [x0, y0, x1, y1] = box;
  const int v = how.v ? *how.v : room.pick(name);
  const Part& part = room.partOf(name, v);
  for (int k = 0; k < how.tries; k++) {
    const int side = dice.random() < how.near ? dice.range(4) : -1;
    double turn = side >= 0 ? turnOf(side) : dice.choice({0, 90, 180, -90});
    turn += dice.uniform(-7, 7);
    const Box b = footOf(part, turn);
    const auto [p, q, r, t] = b;
    if (r - p > x1 - x0 - 1 || t - q > y1 - y0 - 1) continue;
    double x = dice.uniform(x0 - p + 0.3, x1 - r - 0.3), y = dice.uniform(y0 - q + 0.3, y1 - t - 0.3);
    const double gap = dice.uniform(0.3, 0.55);
    if (side == 0) y = y1 - t - gap;
    else if (side == 1) x = x1 - r - gap;
    else if (side == 2) y = y0 - q + gap;
    else if (side == 3) x = x0 - p + gap;
    const Box at = {x + p, y + q, x + r, y + t};
    if (how.flat) {                               // not under the building, but on driveways and paths
      if (std::all_of(built.begin(), built.end(), [&](const Box& w) { return at[0] > w[2] + 0.1 || at[2] < w[0] - 0.1 || at[1] > w[3] + 0.1 || at[3] < w[1] - 0.1; })
          && x0 < at[0] && y0 < at[1] && at[2] < x1 && at[3] < y1) {
        room.putAt(room.make(name, v), matrix(x, y, LEVEL + 0.0008, turn));
        return true;
      }
      continue;
    }
    bool fits = isFree(at);
    if (how.stray && !fits && lane) {             // it must leave more than half of the driveway
      std::vector<Box> others;
      for (const auto& one : taken) if (std::find(drives.begin(), drives.end(), one) == drives.end()) others.push_back(one);
      fits = isFree(at, 0.1, others) && std::max((*lane)[2] - at[2], at[0] - (*lane)[0]) > 1.6;
    }
    if (!fits) continue;
    const double far = how.by ? dist(*how.by, {x, y}) : 0;
    if (!best || far < best->far) best = Best{far, x, y, turn, at};
    if (!how.by) break;                           // else the closest of a few
  }
  if (!best) return false;
  taken.push_back({best->box[0] - 0.12, best->box[1] - 0.12, best->box[2] + 0.12, best->box[3] + 0.12});
  room.putAt(room.make(name, v), matrix(best->x, best->y, LEVEL + 0.0005, best->turn));
  return true;
}

void Plot::things() {
  const double space = (box[2] - box[0]) * (box[3] - box[1]) - (house[2] - house[0]) * (house[3] - house[1]);
  const double busy = much * space / 250 * (1 - (garden.neat() ? 0.75 : 0.5) * garden.share);        // 1 for a yard of the usual size
  const auto some = [&](double often) { const double many = often * busy, more = dice.random(); return static_cast<int>(many) + (more < rest(many, 1)); };
  using Names = std::vector<std::string>;
  for (auto& one : solidFaces) for (int k = some(0.7); k > 0; k--) {       // what leans against a wall
    Face& face = one.face;
    const auto name = dice.choice(Names{"Leaning things", "Leaning things", "Firewood", "Bench"});
    const double spot = dice.uniform(face.ends[0], face.ends[1]);
    const int v = room.pick(name);
    const Part& part = room.partOf(name, v);
    const auto [p, q] = spanOn(face, spot, part.low[0], part.high[0]);
    const double other = face.line + face.way * 1.05, c = std::min(face.line, other), d = std::max(face.line, other);
    const Box at = inward(face.side % 2 == 0 ? Box{p, c, q, d} : Box{c, p, d, q});
    if (isFree(at, -0.3) && hangOn(room, face, name, spot, 0, {v, true})) taken.push_back(at);
  }
  const double x0 = box[0], y0 = box[1], x1 = box[2], y1 = box[3];
  struct End { double key; Spot at; };
  std::vector<End> order;
  for (const Spot& c : {Spot{x0, y0}, Spot{x1, y0}, Spot{x0, y1}, Spot{x1, y1}}) order.push_back({-dist(c, doorOut->at) - dice.uniform(0, 5), c});
  std::stable_sort(order.begin(), order.end(), [](const End& a, const End& b) { return a.key < b.key; });
  std::vector<Spot> heaps;                        // rough things are kept together, away from the door
  const int many = dice.choice({1, 1, 2});
  for (int k = 0; k < many; k++) heaps.push_back(order[static_cast<std::size_t>(k)].at);
  const Spot by = {gate, y0 + 1}, water = dice.choice({order[1].at, order[2].at, order[3].at}), door = doorOut->at;
  if (much > 0.5 && dice.random() < 0.4) standOn("Skip", {.by = Spot{gate, y0 + 5}});                // a lorry has to reach it
  if (dice.random() < 0.35) standOn("Water tank", {.by = water});
  const auto with = [&](std::vector<Spot> first) { append(first, heaps); return first; };
  struct Lot { const char* name; double often, near; std::vector<Spot> by; };
  const std::vector<Lot> lots = {{"Pallets", 1.6, 0.85, heaps}, {"Scrap", 1.4, 0.9, heaps}, {"Heap", 0.5, 0.6, heaps}, {"Blocks", 0.7, 0.85, heaps}, {"Drum", 1.6, 0.85, heaps}, {"Cable drum", 0.7, 0.6, heaps},
    {"Wheelbarrow", 0.7, 0.5, heaps}, {"Wheelie bin", 0.5, 1.0, {by}}, {"Cone", 0.8, 0.3, with({by})}, {"Crate", 1.0, 0.7, with({door})}, {"Bucket", 1.0, 0.5, {door, water}},
    {"Tyres", 0.5, 0.9, {heaps[0], garage ? Spot{garage->box[0], garage->box[1]} : heaps.back()}}};
  for (const auto& lot : lots) for (int k = some(lot.often); k > 0; k--) {
    std::optional<int> v;
    if (std::string_view(lot.name) == "Crate") v = dice.choice({1, 3, 7});
    const Spot to = dice.choice(lot.by);
    standOn(lot.name, {.v = v, .near = lot.near, .tries = 14, .by = to});
  }
  const int tidy = dice.choice({0, 0, 1}), messy = dice.choice({2, 3, 4}), usual = dice.choice({0, 1, 2});      // all three are thrown
  for (int k = room.wish.clutter == "tidy" ? tidy : room.wish.clutter == "messy" ? messy : usual; k > 0; k--) {      // and some where they do not belong
    const auto name = dice.choice(Names{"Bucket", "Crate", "Cone", "Wheelbarrow", "Pallets", "Drum", "Tyres"});
    std::optional<int> v;
    if (name == "Crate") v = dice.choice({1, 3, 7});
    else if (name == "Tyres") v = 0;
    else if (name == "Drum") v = 1;
    standOn(name, {.v = v, .near = 0.0, .stray = true});
  }
  for (int k = some(dice.choice({0.0, 0.0, 1.5, 3.0})); k > 0; k--) standOn("Puddle", {.near = 0.1, .flat = true});
  for (int k = some(3.5); k > 0; k--) {           // light litter that blew up against the edges
    const auto name = dice.choice(Names{"Drink can", "Drink can", "Packet", "Loose paper", "Cup"});
    std::optional<int> v;
    if (name == "Drink can") v = dice.choice({3, 4});
    else if (name == "Cup") v = dice.choice({2, 3});
    standOn(name, {.v = v, .near = 0.75, .stray = true});
  }
  if (lane) for (int k = dice.choice({0, 1, 1, 2}); k > 0; k--) {          // where cars stand
    auto stain = room.make("Oil stain");
    const double x = dice.uniform((*lane)[0] + 0.7, (*lane)[2] - 0.7), y = dice.uniform((*lane)[1] + 1.2, (*lane)[3] - 0.8), turn = dice.uniform(0, 360);
    room.putAt(std::move(stain), matrix(x, y, LEVEL + 0.0012, turn));
  }
}

}  // namespace maker
