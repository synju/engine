// The garage, the garden shed, cars and a trailer on a plot, and what is in them.
#include "plots.h"

namespace maker {
namespace {

constexpr double HIGH = 2.7;                      // of a garage: the lower of the two heights walls have
constexpr double HULL = 0.10;
constexpr Spot BAY = {2.5, 2.15};                 // one garage door: how wide and high
constexpr Spot SHED_DOOR = {0.84, 1.9};
constexpr int GLASS = 7;                          // how many ways "Car windows" has them open

bool meets(const Box& a, const std::vector<Box>& others) {
  return std::any_of(others.begin(), others.end(), [&](const Box& t) { return a[0] < t[2] && a[2] > t[0] && a[1] < t[3] && a[3] > t[1]; });
}
/** The way in through there: to where that place looks. */
Way wayIn(const Place& m, const Spot& size) { return {{m[3], m[7], m[11]}, {m[1], m[5]}, size}; }

/** The same calls, from the shed's own middle. */
class Inside : public Frame {
public:
  Inside(const Frame& plot, const Spot& centre, int turn) : plot_(plot), centre_(centre), turn_(turn), quarters_(quarter(turn / 90)) {}
  Place matrix(double x, double y, double z, double degrees, const Triple& scale, double lean) const override {
    const Spot p = turned({x, y}, quarters_);
    return plot_.matrix(centre_[0] + p[0], centre_[1] + p[1], z, degrees + turn_, scale, lean);
  }
  Box outward(const Box& box) const override {
    const auto [a, b, c, d] = turnedBox(box, quarters_);
    return plot_.outward({a + centre_[0], b + centre_[1], c + centre_[0], d + centre_[1]});
  }
private:
  const Frame& plot_;
  Spot centre_;
  int turn_, quarters_;
};

}  // namespace

/** Puts things along the walls inside. door: the side that is left free. */
void Plot::fill(const Frame& in, const Box& b, int door, const Wishes& wishes, const Hangs& hung, std::vector<Box>& occupied) {
  std::vector<int> sides;
  for (int side = 0; side < 4; side++) if (side != door) sides.push_back(side);
  for (const auto& [name, how] : hung) {
    const auto [v, z] = how;
    const Part& part = room.partOf(name, v);
    const auto &least_ = part.low, &most = part.high;
    for (int k = 0; k < 12; k++) {
      const int side = dice.choice(sides);
      const bool level = side % 2 == 0;
      const double from = level ? b[0] : b[1], to = level ? b[2] : b[3];
      if (to - from < most[0] - least_[0] + 0.3) continue;
      const double spot = dice.uniform(from + 0.15 - std::min(least_[0], -most[0]), to - 0.15 - std::max(most[0], -least_[0]));
      const double line = b[static_cast<std::size_t>(3 - side)], thick = most[1] - least_[1];
      const int way = side < 2 ? 1 : -1;
      const double x = level ? spot : line, y = level ? line : spot, half = std::max(most[0], -least_[0]) + 0.05;
      const double other = line - way * (thick + 0.05), near = std::min(line, other), far = std::max(line, other);
      const Box own = level ? Box{spot - half, near, spot + half, far} : Box{near, spot - half, far, spot + half};
      if (meets(own, occupied)) continue;
      occupied.push_back(own);
      room.putAt(room.make(name, v), in.matrix(x, y, z, turnOf(side)));
      break;
    }
  }
  for (const auto& [name, shape] : wishes) {
    const int v = shape ? *shape : room.pick(name);
    const Part& part = room.partOf(name, v);
    for (int k = 0; k < 25; k++) {
      const int side = dice.choice(sides);
      const double turn = turnOf(side) + dice.uniform(-3, 3);
      const auto [p, q, r, t] = footOf(part, turn);
      if (r - p > b[2] - b[0] - 0.05 || t - q > b[3] - b[1] - 0.05) continue;
      double x = dice.uniform(b[0] - p, b[2] - r), y = dice.uniform(b[1] - q, b[3] - t);
      if (side == 0) y = b[3] - t - 0.02;
      else if (side == 1) x = b[2] - r - 0.02;
      else if (side == 2) y = b[1] - q + 0.02;
      else x = b[0] - p + 0.02;
      const Box own = {x + p, y + q, x + r, y + t};
      if (meets(own, occupied)) continue;
      occupied.push_back({own[0] - 0.04, own[1] - 0.04, own[2] + 0.04, own[3] + 0.04});
      room.putAt(room.make(name, v), in.matrix(x, y, LEVEL + 0.0125, turn));
      break;
    }
  }
}

/** What a camera cannot go through: the walls with their ways in, (from, to, height that is open), and the roof. */
void Plot::fenceIn(const Frame& in, const Box& b, double thick, double high, int door, const std::vector<Triple>& open, double top) {
  const auto [x0, y0, x1, y1] = b;
  const auto add = [&](const Box& one, double from, double to) {
    if (!(one[2] > one[0] && one[3] > one[1] && to > from)) return;
    const auto [p, q, r, t] = in.outward(one);
    room.blocks.push_back({p, q, from, r, t, to});
  };
  const std::array<Box, 4> sides = {{{x0, y1 - thick, x1, y1}, {x1 - thick, y0, x1, y1}, {x0, y0, x1, y0 + thick}, {x0, y0, x0 + thick, y1}}};
  for (int side = 0; side < 4; side++) if (side != door) add(sides[static_cast<std::size_t>(side)], -1, high);
  double x = x0;
  for (const auto& [p, q, h] : sorted(open)) {
    add({x, y0, p, y0 + thick}, -1, high);
    add({p, y0, q, y0 + thick}, h, high);
    x = q;
  }
  add({x, y0, x1, y0 + thick}, -1, high);
  add({x0, y0, x1, y1}, high, top);
}

/** The walls, roof, doors and what is in it. */
void Plot::garageAndInside() {
  if (!garage) return;
  const auto [x0, y0, x1, y1] = garage->box;
  const int many = garage->cars;
  const auto outside = std::find_if(room.items.begin(), room.items.end(), [](const Item& i) { return i.name == "Outer wall"; });
  if (outside == room.items.end()) throw std::runtime_error("no outer wall to copy");
  int v = outside->variant;
  auto look = outside->look;
  if (!(garage->annex || dice.random() < 0.6)) { v = room.pick("Outer wall"); look = room.newLook(); }                 // as the building is, or of its own
  std::vector<double> middles, shares;
  if (many == 1) middles = {(x0 + x1) / 2};
  else for (const int s : {-1, 1}) middles.push_back((x0 + x1) / 2 + s * (x1 - x0) / 4);
  const std::string kind = dice.choice({"roll", "roll", "tilt", "tilt", "pair", "pair"});
  constexpr std::array<double, 4> steps = {0.0, 0.35, 0.65, 0.97};         // LIFTS in openings.h
  for (std::size_t n = 0; n < middles.size(); n++) {
    if (kind == "roll") { shares.push_back(steps[static_cast<std::size_t>(dice.weighted({0.2, 0.1, 0.25, 0.45}))]); continue; }
    const double some = dice.uniform(0.25, 0.6), most = dice.uniform(0.6, 1.0);
    shares.push_back(dice.choices({0.0, some, most}, {0.2, 0.3, 0.5}));
  }
  const bool shut = *std::max_element(shares.begin(), shares.end()) == 0;
  const auto spotOn = [&](int side, double x, double y) { return turned({x, y}, quarters)[static_cast<std::size_t>(real(side) % 2)]; };      // how far along a wall on that side, in the room's directions
  std::vector<Opened> holes;
  for (const double x : middles) holes.push_back({real(2), spotOn(2, x, y0), 0, BAY[0], BAY[1]});
  Value window;
  double glass = 0;
  if (!shut && dice.random() < 0.7) {
    std::vector<int> out;
    for (const int s : {-1, 1}) if (!garage->annex || std::fabs((s > 0 ? x1 : x0) - (s > 0 ? house[2] : house[0])) < 0.01) out.push_back(s);
    const int s = dice.choice(out);
    const double across = dice.choice({0.8, 1.1}), tall = 0.6;
    const double y = dice.uniform(y0 + 1.6, y1 - 1.2), z = BAY[1] - tall;  // its top on one line with the doors'
    const int side = s > 0 ? 1 : 3;
    holes.push_back({real(side), spotOn(side, s > 0 ? x1 : x0, y), z, across, tall});
    window = Value::List{s, rounded(y - (y0 + y1) / 2, 5), across, tall, z};
    glass = across * tall;
  }
  const bool ridge = !garage->annex && dice.random() < 0.6;
  const int front = real(2);
  Building over;
  if (ridge) {
    over.quarters = (front + 1) % 2;
    over.slope = std::tan(radians(many == 1 ? dice.uniform(14, 26) : dice.uniform(12, 18)));
    over.cover = dice.range(2, 7);
    over.over = dice.uniform(0.15, 0.3);
  }
  building(outward(garage->box), v, look, HIGH, front, holes, over, false);
  const double up = ridge ? over.slope * (x1 - x0) / 2 : 0.0;
  room.top = std::max(room.top, HIGH + up + 0.4);
  Value::List leaves_;
  for (std::size_t n = 0; n < middles.size(); n++) leaves_.push_back(Value::List{rounded(middles[n] - (x0 + x1) / 2, 4), kind, rounded(shares[n], 3)});
  const int inside = room.pick("Garage");
  const auto insideLook = room.newLook();
  room.cutToSize("Garage", inside, insideLook, matrix((x0 + x1) / 2, (y0 + y1) / 2, 0.0), {{"width", rounded(x1 - x0, 4)}, {"depth", rounded(y1 - y0, 4)}, {"high", HIGH}, {"flat", !ridge},
    {"doors", leaves_}, {"window", window}});
  if (kind == "roll") {
    const int shape = room.pick("Roll-up door");
    const auto own = room.newLook();
    for (std::size_t n = 0; n < middles.size(); n++) {
      const auto step = static_cast<int>(std::find(steps.begin(), steps.end(), shares[n]) - steps.begin());
      for (const int part : {0, 1 + step}) room.putAt(room.make("Roll-up door", shape, own, {{"part", part}}), matrix(middles[n], y0 + HULL + 0.05, 0.0, 180));
    }
  }
  const auto openHigh = [&](double share) { return kind != "pair" ? share * BAY[1] : BAY[1] * (share > 0.3); };
  std::vector<Triple> open;
  for (std::size_t n = 0; n < middles.size(); n++) open.push_back({middles[n] - BAY[0] / 2, middles[n] + BAY[0] / 2, openHigh(shares[n])});
  fenceIn(*this, garage->box, HULL, HIGH, 2, open, HIGH + 0.25);
  const Box in = {x0 + HULL, y0 + HULL, x1 - HULL, y1 - HULL};
  const double space = 2 * (in[2] - in[0] + in[3] - in[1]) * HIGH + (in[2] - in[0]) * (in[3] - in[1]);
  room.sheds.push_back({outward(in), HIGH, HIGH + up, (sum(shares, [](double x) { return x; }) * BAY[0] * BAY[1] + glass) / space});
  for (std::size_t n = 0; n < middles.size(); n++)
    if (const double h = openHigh(shares[n]); h > 0.3) room.ways.push_back(wayIn(matrix(middles[n], y0 + HULL / 2, h / 2), {BAY[0], h}));
  if (shut) return;                               // nobody sees what is in it
  std::vector<Box> occupied;
  for (const double x : middles) occupied.push_back({x - BAY[0] / 2, in[1], x + BAY[0] / 2, in[1] + 0.5});
  for (const double x : middles) {                // a car, or an empty place that stays free to fly in
    if (dice.random() < (many == 1 ? 0.45 : 0.5)) {
      const int shape = room.pick("Car");
      const auto& least_ = room.partOf("Car", shape).low;
      const double y = in[3] + least_[1] - dice.uniform(0.25, 0.6);
      if (y + least_[1] > in[1] + 0.12) {
        double turn = dice.choice({0, 0, 180});
        turn += dice.uniform(-1, 1);
        park(shape, matrix(x, y, LEVEL + 0.0005, turn));
        occupied.push_back({x + least_[0] - 0.08, y + least_[1] - 0.05, x - least_[0] + 0.08, y - least_[1] + 0.05});
        continue;
      }
    }
    occupied.push_back({x - 0.75, in[1], x + 0.75, in[3] - 1.3});
  }
  const double busy = std::min(much, 1.6);
  const Wishes all = {{"Storage shelf", {}}, {"Tyres", {}}, {"Bicycle", {}}, {"Metal rack", {}}, {"Cardboard box", {}}, {"Toolbox", {}}, {"Storage shelf", {}},
    {"Spare wood", 0}, {"Mower", {}}, {"Drum", 0}, {"Cardboard box", {}}, {"Bucket", {}}};
  Wishes wishes;
  for (const auto& w : all) if (dice.random() < 0.55 * busy + 0.15) wishes.push_back(w);
  Hangs hung;
  if (dice.random() < 0.5) hung.push_back({"Garden tools", {room.pick("Garden tools"), 1.45}});
  fill(*this, in, 2, wishes, hung, occupied);
}

/** A car, and the glass in its doors: all up more often than not, else one or two of them some way down. */
void Plot::park(int shape, const Place& where) {
  const int how = dice.random() < 0.55 ? 0 : dice.range(1, GLASS);
  const std::int64_t look = dice.range(1, 1000000);                        // colour, dirt and age, the same for both
  room.putAt(room.make("Car", shape, look), where);
  room.putAt(room.make("Car windows", shape * GLASS + how, look), where);
}

/** On the driveway, and a trailer somewhere. */
void Plot::cars() {
  if (!lane) return;
  const double x0 = (*lane)[0], x1 = (*lane)[2], y0 = box[1] + 2.2, y1 = (*lane)[3] - (garage || big ? 1.7 : 0.4);     // not in the way of the gate
  if (dice.random() < 0.6) {
    const int shape = room.pick("Car");
    const double half = -room.partOf("Car", shape).low[1];
    if (y1 - y0 > 2 * half) {
      const double x = (x0 + x1) / 2 + dice.uniform(-0.2, 0.2), y = dice.uniform(y0 + half, y1 - half);
      double turn = dice.choice({0, 180, 180});
      turn += dice.uniform(-3, 3);
      park(shape, matrix(x, y, LEVEL + 0.0005, turn));
    }
  }
  if (dice.random() < 0.4) standOn("Trailer", {.near = 0.8});
}

/** Where a shed stands: in a corner or along an edge, its door to the inside of the plot. */
void Plot::findShed() {
  const auto [x0, y0, x1, y1] = box;
  if (dice.random() > 0.6) return;
  for (int n = 0; n < 60; n++) {
    const double across = n < 20 ? dice.uniform(1.9, 3.0) : dice.uniform(1.9, 2.3), deep = n < 20 ? dice.uniform(1.9, 4.0) : dice.uniform(1.9, 2.4);
    const int side = dice.choice({0, 0, 1, 3, 2});                         // what its back is to
    const bool level = side % 2 == 0;
    const double w = level ? across : deep, d = level ? deep : across;
    const double gap = dice.uniform(0.35, 0.7), behind = dice.uniform(0.35, 0.7);
    const double from = level ? x0 + gap : y0 + gap, to = level ? x1 - gap - w : y1 - gap - d;
    const double at = dice.random() < 0.65 ? dice.choice({from, to}) : dice.uniform(from, to);
    const double x = level ? at : side == 1 ? x1 - behind - w : x0 + behind, y = !level ? at : side == 0 ? y1 - behind - d : y0 + behind;
    const Box one = {x, y, x + w, y + d};
    const Box clear = side == 0 ? Box{x, y - 1.15, x + w, y} : side == 1 ? Box{x - 1.15, y, x, y + d} : side == 2 ? Box{x, y + d, x + w, y + d + 1.15} : Box{x + w, y, x + w + 1.15, y + d};
    if (!isFree({std::min(one[0], clear[0]), std::min(one[1], clear[1]), std::max(one[2], clear[2]), std::max(one[3], clear[3])}, 0.2)) continue;
    const double door = dice.uniform(-1, 1) * (across / 2 - 0.6);
    shed = Shed{one, side, across, deep, door, dice.choice({-1, 1})};
    taken.push_back({one[0] - 0.2, one[1] - 0.2, one[2] + 0.2, one[3] + 0.2});
    taken.push_back(clear);
    built.push_back(one);
    return;
  }
}

/** A path from the shed's door to the nearest path or driveway, with one corner. Nothing when a building is in the way. */
std::vector<Box> Plot::wayToShed() const {
  constexpr double half = 0.42;
  constexpr std::array<int, 4> QUARTERS = {0, 3, 2, 1};
  constexpr std::array<Spot, 4> OUT = {{{0, -1}, {-1, 0}, {0, 1}, {1, 0}}};
  const auto side = static_cast<std::size_t>(shed->side);
  const Box& own = shed->box;
  const Spot off = turned({shed->door, -shed->deep / 2}, QUARTERS[side]), out = OUT[side];
  const double x = (own[0] + own[2]) / 2 + off[0], y = (own[1] + own[3]) / 2 + off[1];
  const Spot start = {x, y};
  std::optional<std::pair<double, std::vector<Box>>> best;
  auto to = ways;
  append(to, drives);
  for (const auto& [a, b, c, d] : to) for (const Spot& end : {Spot{std::min(std::max(x, a + half), c - half), std::min(std::max(y, b + half), d - half)}, Spot{(a + c) / 2, (b + d) / 2}})
    for (const Spot& corner : {Spot{x, end[1]}, Spot{end[0], y}}) {
      std::vector<Box> legs;
      for (const auto& [p, q] : {std::pair{start, corner}, std::pair{corner, end}}) if (std::fabs(p[0] - q[0]) + std::fabs(p[1] - q[1]) > 0.05) {
        const double u = half * (p[0] == q[0] || !legs.empty()), v = half * (p[1] == q[1] || !legs.empty());
        legs.push_back({std::min(p[0], q[0]) - u, std::min(p[1], q[1]) - v, std::max(p[0], q[0]) + u, std::max(p[1], q[1]) + v});
      }
      const Spot next = corner != start ? corner : end;
      const double dx = next[0] - x, dy = next[1] - y;
      if (dx * out[0] + dy * out[1] < 0.4 || std::fabs(dx * out[1]) + std::fabs(dy * out[0]) > 0.05) continue;             // it starts straight ahead of the door
      const auto wrong = [&](const Box& l) {
        return l[0] < box[0] + 0.2 || l[1] < box[1] + 0.2 || l[2] > box[2] - 0.2 || l[3] > box[3] - 0.2
          || std::any_of(built.begin(), built.end(), [&](const Box& k) { return k != own && l[0] < k[2] + 0.4 && l[2] > k[0] - 0.4 && l[1] < k[3] + 0.4 && l[3] > k[1] - 0.4; });
      };
      if (std::any_of(legs.begin(), legs.end(), wrong)) continue;
      std::pair one{std::fabs(x - end[0]) + std::fabs(y - end[1]), std::move(legs)};
      if (!best || one < *best) best = std::move(one);
    }
  return best ? best->second : std::vector<Box>{};
}

/** The shed itself, and what is in it. */
void Plot::shedAndInside() {
  if (!shed) return;
  const auto [b, side, across, deep, door, way] = *shed;
  const int v = room.pick("Shed");
  const std::string kind = dice.choice({"gable", "gable", "lean"});
  const double slope = kind == "gable" ? dice.uniform(0.3, 0.55) : dice.uniform(0.1, 0.18), high = 2.1;
  const double some = dice.uniform(25, 60), most = dice.uniform(60, 125), open = dice.choices({0.0, some, most}, {0.12, 0.33, 0.55});
  Value window;
  if (v != 1 && dice.random() < 0.6) {
    const int s = dice.choice({-1, 1});
    window = Value::List{s, rounded(dice.uniform(-1, 1) * (deep / 2 - 0.7), 4)};
  }
  const int turn = turnOf(side);
  const Spot centre = {(b[0] + b[2]) / 2, (b[1] + b[3]) / 2};
  room.cutToSize("Shed", v, room.newLook(), matrix(centre[0], centre[1], 0.0, turn), {{"width", rounded(across, 4)}, {"depth", rounded(deep, 4)}, {"high", high}, {"roof", Value::List{kind, rounded(slope, 4)}},
    {"door", rounded(door, 4)}, {"way", way}, {"much", rounded(open, 2)}, {"window", window}});
  const double up = slope * across * (kind == "gable" ? 0.5 : 1.0);
  // inside, worked out as if its door were in front, and turned like it
  const double skin = v == 0 ? 0.075 : 0.05;
  const Box in = {-across / 2 + skin, -deep / 2 + skin, across / 2 - skin, deep / 2 - skin};
  const Inside inside(*this, centre, turn);
  const auto [dw, dh] = SHED_DOOR;
  fenceIn(inside, {-across / 2, -deep / 2, across / 2, deep / 2}, 0.04, high, 2, {{door - dw / 2, door + dw / 2, dh * (open > 30)}}, high + up);
  const double space = 2 * (across + deep) * high + across * deep;
  room.sheds.push_back({inside.outward(in), high, high + up, (dw * dh * std::sin(radians(std::min(open, 90.0))) + (window.none() ? 0 : 0.33)) / space});
  if (open > 30) room.ways.push_back(wayIn(inside.matrix(door, -deep / 2, dh / 2, 0, {1, 1, 1}, 0), {dw, dh}));
  if (open == 0 && window.none()) return;
  // the way in stays free, and some space to turn round
  std::vector<Box> occupied = {{door - 0.5, in[1], door + 0.5, in[1] + std::min(1.0, deep * 0.45)}, {std::min(door, 0.0) - 0.3, in[1], std::max(door, 0.0) + 0.3, deep / 2 - 0.75}};
  const double busy = std::min(much, 1.6);
  const Wishes all = {{"Storage shelf", dice.choice({1, 2})}, {"Mower", {}}, {"Soil bags", {}}, {"Plant pots", {}}, {"Wheelbarrow", {}}, {"Watering can", {}}, {"Bucket", {}}, {"Spare wood", 0}, {"Plant pots", {}}, {"Tyres", 0}};
  Hangs hung = {{"Garden tools", {room.pick("Garden tools"), 1.4}}};
  if (dice.random() < 0.3) hung.push_back({"Hose", {0, 1.2}});
  Wishes wishes;
  for (const auto& w : all) if (dice.random() < 0.5 * busy + 0.25) wishes.push_back(w);
  fill(inside, in, 2, wishes, hung, occupied);
}

}  // namespace maker
