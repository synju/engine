#include "engine/room.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <exception>
#include <map>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include "engine/image.h"
#include "engine/press.h"
#include "engine/stored_room.h"

namespace engine {

namespace {

constexpr int LEVELS = StoredRoom::LEVELS;
constexpr std::size_t PER_FRAME = 12u << 20;      // bytes sent to the graphics card in one frame, so none takes long
constexpr std::size_t WAITING = 96u << 20;        // bytes that may lie ready; then loading waits
constexpr float NEAR_ENOUGH = 1.0f;               // points this far apart on the screen, in dots, may be one
constexpr float ROUGH_FIRST = 0.1f;               // a rough copy goes before fine ones that are up to ten times as near
constexpr int SMALL = 256;                        // how wide a picture is at first
constexpr float NEVER = 1e9f;

float away(const Box& box, Vec3 eye) {
  return length({std::max({box.low.x - eye.x, 0.0f, eye.x - box.high.x}), std::max({box.low.y - eye.y, 0.0f, eye.y - box.high.y}), std::max({box.low.z - eye.z, 0.0f, eye.z - box.high.z})});
}

/** A part of the picture: from left, low to right, high, all of it is -1 to 1. */
struct Part { float left = -1, low = -1, right = 1, high = 1; };
using Seen = std::vector<std::optional<Part>>;     // of each zone where it can be seen; empty: everything may be anywhere

/** Where a box is in the picture, as far as that lies in `all`. */
std::optional<Part> framed(const Box& box, const Mat4& view, const Part& all) {
  Part part{9, 9, -9, -9};
  int behind = 0;
  for (int k = 0; k < 8; k++) {
    const float x = k & 1 ? box.high.x : box.low.x, y = k & 2 ? box.high.y : box.low.y, z = k & 4 ? box.high.z : box.low.z;
    const auto row = [&](std::size_t n) { return view.m[n] * x + view.m[4 + n] * y + view.m[8 + n] * z + view.m[12 + n]; };
    const float w = row(3);
    if (w < 0.01f) { behind++; continue; }
    const float a = row(0) / w, b = row(1) / w;
    part = {std::min(part.left, a), std::min(part.low, b), std::max(part.right, a), std::max(part.high, b)};
  }
  if (behind == 8) return {};
  if (behind) return all;                         // partly next to the eye: anywhere
  part = {std::max(part.left, all.left), std::max(part.low, all.low), std::min(part.right, all.right), std::min(part.high, all.high)};
  if (part.left < part.right && part.low < part.high) return part;
  return {};
}

/** Whether any of a box can be in that part of the picture. */
bool within(const Box& box, const Mat4& view, const Part& part) {
  int left = 0, right = 0, low = 0, high = 0, behind = 0;
  for (int k = 0; k < 8; k++) {
    const float x = k & 1 ? box.high.x : box.low.x, y = k & 2 ? box.high.y : box.low.y, z = k & 4 ? box.high.z : box.low.z;
    const auto row = [&](std::size_t n) { return view.m[n] * x + view.m[4 + n] * y + view.m[8 + n] * z + view.m[12 + n]; };
    const float a = row(0), b = row(1), w = row(3);
    left += a < part.left * w; right += a > part.right * w; low += b < part.low * w; high += b > part.high * w; behind += w < 0;
  }
  return left < 8 && right < 8 && low < 8 && high < 8 && behind < 8;
}

/** Through which holes one sees what, from room to room. */
void lookOn(const StoredRoom& room, const Sight& sight, int zone, const Part& part, std::vector<int>& path, Seen& seen) {
  std::optional<Part>& had = seen[static_cast<std::size_t>(zone)];
  had = had ? Part{std::min(had->left, part.left), std::min(had->low, part.low), std::max(had->right, part.right), std::max(had->high, part.high)} : part;
  if (path.size() > 4) return;
  for (const Way& one : room.ways) {
    if (one.from != zone && one.to != zone) continue;
    const int on = one.from == zone ? one.to : one.from;
    if (on < 0 || on > room.areas || std::find(path.begin(), path.end(), on) != path.end()) continue;
    // Only from this side of the wall, or from inside the hole.
    if (dot(one.way, sight.at - (one.box.low + one.box.high) * 0.5f) * (one.from == zone ? 1.0f : -1.0f) > 0.3f) continue;
    const std::optional<Part> next = holds(one.box, sight.at, 0.1f) ? part : framed(one.box, sight.view, part);
    if (!next) continue;
    path.push_back(on);
    lookOn(room, sight, on, *next, path, seen);
    path.pop_back();
  }
}

Seen seenFrom(const StoredRoom& room, const Sight& sight) {
  if (!sight.hides) return {};
  int here = -1; bool wall = false;
  for (int k = 0; k < room.areas; k++) {
    if (here < 0 && room.isIn(static_cast<std::size_t>(k), sight.at)) here = k;
    wall |= room.isIn(static_cast<std::size_t>(k), sight.at, 0.35f);
  }
  if (here < 0 && wall) return {};
  if (here < 0) here = room.areas;
  Seen seen(static_cast<std::size_t>(room.areas) + 1);
  std::vector<int> path{here};
  lookOn(room, sight, here, {}, path, seen);
  return seen;
}

}  // namespace

bool within(const Box& box, const Mat4& view) { return within(box, view, Part{}); }

struct Room::Inside {
  Inside(Window& window_, const std::string& folder_, const std::string& textures_, const Fineness& fineness_) : window(window_), room(folder_, textures_), folder(folder_), textures(textures_), fineness(fineness_) {}

  /** How wide a picture gets, 0 for all of it. */
  int widest(const StoredRoom::Picture& one) const { return fineness.sharpest && one.widest > fineness.sharpest ? fineness.sharpest : one.widest; }

  enum class Step { None, Asked, There };

  struct Piece {                                  // one that is placed has only its own parts, want and urgent: for the rest see own
    std::array<Step, LEVELS> steps{};
    std::array<std::optional<Mesh>, LEVELS> meshes;
    std::array<std::vector<StoredRoom::Part>, LEVELS> parts;
    std::array<std::uint32_t, LEVELS> dark{}, solid{};
    int want = LEVELS - 1;                        // the level that is good enough from here
    float urgent = NEVER;                         // less is sooner: near and large
    bool paned = false;                           // its flat glass is among the panes
  };
  struct Shown {                                  // a picture
    Step small = Step::None, sharp = Step::None;
    std::optional<Texture> texture;
    std::size_t bytes = 0;
    float urgent = NEVER;                         // that of the most urgent piece that has it
  };
  enum class What { Piece, Picture, Light, Samples, Again };
  struct Job { What what; std::size_t number; int level; };               // level of a picture: 1 small, 0 sharp
  struct Renewed { std::vector<Time> times; std::vector<Lamp> lamps; std::vector<StoredRoom::Sample> samples; News::Relit relit; };
  struct Done { Job job; StoredRoom::Chunk chunk; Image image; std::optional<Pressed> pressed; std::vector<StoredRoom::Sample> samples; std::size_t bytes; std::optional<Renewed> renewed = {}; };

  Window& window;
  StoredRoom room;                                // the loaders do not look at its times and lamps, which can change: see Room::again
  const std::string folder, textures;
  const Fineness fineness;
  const bool pressing = window.pressed();
  Texture grey{}, even{}, middling{}, light{};    // in place of pictures that are not there yet: of colours, bumps and roughness
  std::vector<Texture> rows;
  News fresh;
  std::vector<Pane> panes;

  // Shared with the loaders: only touched while `lock` is held. What is ready to draw is only the drawing thread's own.
  mutable std::mutex lock;
  std::condition_variable news;
  std::vector<Piece> pieces;
  std::vector<std::vector<std::size_t>> twins;    // of each piece: those that are placed with its shape
  std::vector<Shown> pictures;
  std::vector<int> others;                        // see Room::also
  std::vector<Done> ready;
  std::size_t waiting = 0;                        // bytes in `ready`
  std::exception_ptr problem;
  std::vector<Step> layers; bool sampled = false;
  std::vector<char> old;                          // layers that are there, but have a better one in the file now
  bool again = false, renewing = false; std::optional<Renewed> renewed;                // asked for; being read; and there, but told only once all layers are
  bool stop = false;

  std::size_t bytes = 0;
  std::vector<std::thread> loaders;

  /** What is needed most now. Marks it as asked for. */
  std::optional<Job> next() {
    for (std::size_t k = 0; k < layers.size(); k++) if (layers[k] == Step::None) { layers[k] = Step::Asked; return Job{What::Light, k, 0}; }
    for (std::size_t k = 0; k < old.size(); k++) if (old[k] && layers[k] == Step::There) { old[k] = false; layers[k] = Step::Asked; return Job{What::Light, k, 1}; }
    if (again && !renewing && sampled) { again = false; renewing = true; return Job{What::Again, 0, 0}; }
    if (!sampled) { sampled = true; return Job{What::Samples, 0, 0}; }
    std::optional<Job> best;
    float least = NEVER;
    const auto offer = [&](float urgent, Job job) { if (urgent < least) { least = urgent; best = job; } };
    for (std::size_t k = 0; k < pieces.size(); k++) {
      const Piece& one = pieces[k];
      const int rough = room.same(k, LEVELS - 1), want = room.same(k, one.want);
      const std::size_t whose = room.owner(k);
      const auto& steps = pieces[whose].steps;
      if (std::all_of(steps.begin(), steps.end(), [](Step s) { return s == Step::None; })) offer(one.urgent * ROUGH_FIRST, {What::Piece, whose, rough});
      else if (steps[static_cast<std::size_t>(want)] == Step::None) offer(one.urgent, {What::Piece, whose, want});
    }
    for (std::size_t k = 0; k < pictures.size(); k++) {
      const Shown& one = pictures[k];
      if (one.urgent >= NEVER) continue;          // nothing that is there has it
      if (one.small == Step::None) offer(one.urgent * ROUGH_FIRST, {What::Picture, k, 1});
      else if (one.small == Step::There && one.sharp == Step::None) offer(one.urgent, {What::Picture, k, 0});
    }
    if (best) {
      if (best->what == What::Picture) (best->level ? pictures[best->number].small : pictures[best->number].sharp) = Step::Asked;
      else pieces[best->number].steps[static_cast<std::size_t>(best->level)] = Step::Asked;
    }
    return best;
  }

  void load() {
    try {
      File points(room.points);
      std::unique_lock held(lock);
      while (true) {
        std::optional<Job> job;
        news.wait(held, [&] { return stop || (waiting < WAITING && (job = next())); });
        if (stop) return;
        held.unlock();
        Done done{*job, {}, {}, {}, {}, 0};
        if (job->what == What::Light) {
          done.image.dots = room.light(static_cast<int>(job->number));
          done.bytes = done.image.dots.size();
        } else if (job->what == What::Again) {
          const StoredRoom now(folder, textures);
          done.renewed = Renewed{now.times, now.lamps, now.samples(), {now.shadeWide ? now.shade() : std::vector<std::uint8_t>{}, now.ground()}};
        } else if (job->what == What::Samples) done.samples = room.samples();
        else if (job->what == What::Picture) {
          const StoredRoom::Picture& from = room.pictures[job->number];
          done.image = readImage(from.file, job->level ? SMALL : widest(from), from.keep);
          done.bytes = done.image.dots.size();
          if (!job->level && done.image.width > SMALL && pressing && pressable(done.image, from.keep)) {        // pictures this small are not worth it
            done.pressed = press(std::move(done.image), from.keep, from.colour);
            done.image = {done.pressed->width, done.pressed->height, {}};
            done.bytes = done.pressed->bytes();
          }
        } else {
          done.chunk = room.load(points, job->number, job->level);
          done.bytes = done.chunk.corners.size() * sizeof(Corner) + done.chunk.triangles.size() * sizeof(std::uint32_t);
        }
        held.lock();
        waiting += done.bytes;
        ready.push_back(std::move(done));
      }
    } catch (...) {
      const std::lock_guard held(lock);
      if (!problem) problem = std::current_exception();
    }
  }

  /** The flat glass of a piece. What is curved has points that face other ways than their triangle. */
  void findPanes(const StoredRoom::Chunk& chunk, const StoredRoom::Placed& stands) {
    const auto& m = stands.to;
    const Vec3 across{m[0], m[1], m[2]}, along{m[4], m[5], m[6]}, tall{m[8], m[9], m[10]}, a = cross(along, tall), b = cross(tall, across), d = cross(across, along);
    const auto turned = [&](Vec3 v) { return Vec3{dot(a, v), dot(b, v), dot(d, v)}; };          // see placed.glsl
    const auto facing = [](const Corner& one) {
      const float x = static_cast<float>(one.wayX) / 32767, y = static_cast<float>(one.wayY) / 32767, z = 1 - std::abs(x) - std::abs(y);
      return unit(z < 0 ? Vec3{(1 - std::abs(y)) * (x < 0 ? -1.0f : 1.0f), (1 - std::abs(x)) * (y < 0 ? -1.0f : 1.0f), z} : Vec3{x, y, z});
    };
    struct Three { std::array<Vec3, 3> at, to; Vec3 way; float area; bool flat; };
    const auto grow = [](Box& all, Vec3 one) { all.low = {std::min(all.low.x, one.x), std::min(all.low.y, one.y), std::min(all.low.z, one.z)}; all.high = {std::max(all.high.x, one.x), std::max(all.high.y, one.y), std::max(all.high.z, one.z)}; };
    for (const StoredRoom::Part& part : chunk.parts) {
      if (room.materials[static_cast<std::size_t>(part.material)].surface != Surface::Glass) continue;
      std::vector<Three> all;
      for (std::size_t k = part.from; k + 2 < std::size_t{part.from} + part.corners; k += 3) {
        Three one{}; std::array<Vec3, 3>& to = one.to;
        for (std::size_t c = 0; c < 3; c++) { const Corner& from = chunk.corners[chunk.triangles[k + c]]; const Vec3 p{from.x, from.y, from.z}; one.at[c] = Vec3{dot(across, p) + m[3], dot(along, p) + m[7], dot(tall, p) + m[11]}; to[c] = unit(turned(facing(from))); }
        const Vec3 over = cross(one.at[1] - one.at[0], one.at[2] - one.at[0]); one.area = length(over) / 2;
        if (one.area < 1e-6f) continue;
        one.way = over * (0.5f / one.area);
        one.flat = std::none_of(to.begin(), to.end(), [&](Vec3 way) { return std::abs(dot(way, one.way)) < 0.9999f; });
        all.push_back(one);
      }
      std::vector<char> taken(all.size());
      if (std::any_of(all.begin(), all.end(), [](const Three& one) { return !one.flat; })) bent(all, taken, grow);
      for (std::size_t k = 0; k < all.size(); k++) {
        const Three& one = all[k];
        if (taken[k] || !one.flat) continue;
        const float off = dot(one.way, one.at[0]); Box box{one.at[0], one.at[0]};
        for (const Vec3 at : one.at) grow(box, at);
        const Vec3 more{1, 1, 1};
        const auto same = std::find_if(panes.begin(), panes.end(), [&](const Pane& other) { const float side = dot(other.way, one.way); return !other.bend && std::abs(side) > 0.9998f && std::abs(other.off - (side < 0 ? -off : off)) < 0.02f && meet({other.box.low - more, other.box.high + more}, box); });
        if (same == panes.end()) { panes.push_back({one.way, off, box, one.area}); continue; }
        same->area += one.area; grow(same->box, box.low); grow(same->box, box.high);
      }
    }
  }

  /** sums: the area; times the place; times the place by the place (xx xy xz yy yz zz); then times the way, and times the place by the way. */
  static void added(std::array<double, 22>& sums, Vec3 at, Vec3 way, double area) {
    const std::array<double, 3> p{at.x, at.y, at.z}, n{way.x, way.y, way.z};
    std::size_t k = 0;
    sums[k++] += area;
    for (const double one : p) sums[k++] += area * one;
    for (std::size_t i = 0; i < 3; i++) for (std::size_t j = i; j < 3; j++) sums[k++] += area * p[i] * p[j];
    for (const double one : n) sums[k++] += area * one;
    for (const double one : p) for (const double other : n) sums[k++] += area * one * other;
  }
  /** The even bulge that is most like it. A model's glass has small waves, which stretch what it mirrors into stripes; real glass bulges one way only. */
  static void curved(Pane& one) {
    const std::array<double, 22>& s = one.sums;
    const Vec3 u = unit(cross(std::abs(one.way.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0}, one.way)), v = cross(one.way, u);
    const std::array<Vec3, 2> side{u, v};
    const auto part = [](Vec3 of, std::size_t k) { return static_cast<double>(k == 0 ? of.x : k == 1 ? of.y : of.z); };
    constexpr std::array<std::array<std::size_t, 3>, 3> PLACE{{{4, 5, 6}, {5, 7, 8}, {6, 8, 9}}};
    // How the way changes from place to place, both seen in the plane of the glass: spread * change = with.
    std::array<std::array<double, 2>, 2> spread{}, with{};
    for (std::size_t a = 0; a < 2; a++) for (std::size_t b = 0; b < 2; b++) for (std::size_t i = 0; i < 3; i++) for (std::size_t j = 0; j < 3; j++) {
      const double both = part(side[a], i) * part(side[b], j);
      spread[a][b] += both * (s[PLACE[i][j]] - s[1 + i] * s[1 + j] / s[0]);
      with[a][b] += both * (s[13 + 3 * i + j] - s[1 + i] * s[10 + j] / s[0]);
    }
    const double whole = spread[0][0] * spread[1][1] - spread[0][1] * spread[1][0];
    double a = 0, b = 0, d = 0;                   // the change, the same both ways round: a b, b d
    if (whole > 1e-12) {
      a = (spread[1][1] * with[0][0] - spread[0][1] * with[1][0]) / whole; d = (spread[0][0] * with[1][1] - spread[1][0] * with[0][1]) / whole;
      b = ((spread[1][1] * with[0][1] - spread[0][1] * with[1][1]) + (spread[0][0] * with[1][0] - spread[1][0] * with[0][0])) / whole / 2;
    }
    // Along the two directions in which it bulges most and least: none the other way than the most.
    const double turn = 0.5 * std::atan2(2 * b, a - d), c = std::cos(turn), t = std::sin(turn);
    double most = a * c * c + 2 * b * c * t + d * t * t, other = a * t * t - 2 * b * c * t + d * c * c;
    if (most * other < 0) (std::abs(most) < std::abs(other) ? most : other) = 0;
    const Vec3 first = u * static_cast<float>(c) + v * static_cast<float>(t), second = v * static_cast<float>(c) - u * static_cast<float>(t);
    const Vec3 middle{static_cast<float>(s[1] / s[0]), static_cast<float>(s[2] / s[0]), static_cast<float>(s[3] / s[0])}, facing = unit(Vec3{static_cast<float>(s[10]), static_cast<float>(s[11]), static_cast<float>(s[12])});
    for (std::size_t k = 0; k < 3; k++) {
      const Vec3 row = first * static_cast<float>(most * part(first, k)) + second * static_cast<float>(other * part(second, k));
      one.curve[k] = {row.x, row.y, row.z, static_cast<float>(part(facing, k)) - dot(row, middle)};
    }
  }

  /** Windows that are a little curved, as those of a car: each is one pane, as flat as it is on the whole. Those next to each other in one
   *  line are one too. What is curved more, as a jar, is none. */
  void bent(const auto& all, std::vector<char>& taken, const auto& grow) {
    constexpr float LEAST = 0.97f, DEEP = 0.04f;  // how far a part may be turned (its cosine) and lie from the flat one, m
    // What hangs together: triangles with a corner in the same place.
    std::vector<std::pair<std::array<int, 3>, std::uint32_t>> corners;
    for (std::size_t k = 0; k < all.size(); k++) for (const Vec3 at : all[k].at) corners.push_back({{static_cast<int>(std::lround(at.x * 2000)), static_cast<int>(std::lround(at.y * 2000)), static_cast<int>(std::lround(at.z * 2000))}, static_cast<std::uint32_t>(k)});
    std::sort(corners.begin(), corners.end());
    std::vector<std::uint32_t> of(all.size());
    for (std::uint32_t k = 0; k < of.size(); k++) of[k] = k;
    const auto first = [&](std::uint32_t k) { while (of[k] != k) k = of[k] = of[of[k]]; return k; };
    for (std::size_t k = 1; k < corners.size(); k++) if (corners[k].first == corners[k - 1].first) of[first(corners[k].second)] = first(corners[k - 1].second);
    std::map<std::uint32_t, std::vector<std::size_t>> groups;
    for (std::uint32_t k = 0; k < of.size(); k++) groups[first(k)].push_back(k);
    for (const auto& [_, group] : groups) {
      float whole = 0, most = 0; std::size_t largest = group[0]; bool flat = true;
      for (const std::size_t k : group) { whole += all[k].area; flat &= all[k].flat; if (all[k].area > most) { most = all[k].area; largest = k; } }
      if (flat || whole < 0.04f) continue;
      const auto turnedTo = [&](Vec3 way, Vec3 to) { return dot(way, to) < 0 ? way * -1 : way; };
      Vec3 way{};
      for (const std::size_t k : group) if (std::abs(dot(all[k].way, all[largest].way)) > 0.9f) way = way + turnedTo(all[k].way, all[largest].way) * all[k].area;
      way = unit(way);
      float area = 0; Vec3 middle{};
      for (const std::size_t k : group) if (std::abs(dot(all[k].way, way)) > LEAST) { area += all[k].area; middle = middle + (all[k].at[0] + all[k].at[1] + all[k].at[2]) * (all[k].area / 3); }
      if (area < 0.75f * whole) continue;         // curved too much, or a box
      middle = middle * (1 / area);
      const float off = dot(way, middle);
      Pane made{way, off, {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}}, area, 1, middle};
      float least = 1; bool deep = false;
      for (const std::size_t k : group) {
        if (std::abs(dot(all[k].way, way)) <= LEAST) continue;
        least = std::min(least, std::abs(dot(all[k].way, way)));
        for (std::size_t c = 0; c < 3; c++) added(made.sums, all[k].at[c], turnedTo(all[k].to[c], way), all[k].area / 3);
        for (const Vec3 at : all[k].at) { grow(made.box, at); deep |= std::abs(dot(way, at) - off) > DEEP; }
      }
      if (deep) continue;
      made.bend = std::max(std::acos(least), 0.001f);
      for (const std::size_t k : group) taken[k] = 1;
      // A window may come in several pieces of the room, each with its own part of the curve: what touches is one. So are neighbours in one line.
      for (bool more = true; more;) {
        const auto near = [&](const Pane& one, float far) { const Vec3 wide{far, far, far}; return meet({one.box.low - wide, one.box.high + wide}, made.box); };
        const auto next = std::find_if(panes.begin(), panes.end(), [&](const Pane& one) {
          const float side = std::abs(dot(one.way, made.way)), away = std::abs(dot(one.way, made.middle) - one.off);
          return one.bend && ((side > 0.97f && away < 0.12f && near(one, 0.01f)) || (side > 0.995f && away < DEEP && near(one, 0.3f)));
        });
        if ((more = next != panes.end())) {
          const float share = next->area / (made.area + next->area);
          const double same = dot(next->way, made.way) < 0 ? -1 : 1;
          for (std::size_t k = 0; k < made.sums.size(); k++) made.sums[k] += next->sums[k] * (k < 10 ? 1 : same);
          made.bend = std::max(next->bend, made.bend) + std::acos(std::min(std::abs(dot(next->way, made.way)), 1.0f));
          made.way = unit(made.way * (1 - share) + turnedTo(next->way, made.way) * share); made.middle = made.middle * (1 - share) + next->middle * share;
          made.off = dot(made.way, made.middle); made.area += next->area;
          grow(made.box, next->box.low); grow(made.box, next->box.high);
          panes.erase(next);
        }
      }
      curved(made);
      panes.push_back(made);
    }
  }

  void take(Done& done) {
    const std::size_t number = done.job.number, level = static_cast<std::size_t>(done.job.level);
    if (done.job.what == What::Samples) { fresh.samples = std::move(done.samples); return; }
    if (done.job.what == What::Again) { renewed = std::move(done.renewed); renewing = false; return; }
    if (done.job.what == What::Light) {
      window.fill(light, done.image.dots.data(), done.bytes, static_cast<int>(number));
      layers[number] = Step::There;
      if (!level) fresh.light = true;             // else what is seen stays as it was until they are all there
      bytes += done.bytes;
      return;
    }
    if (done.job.what == What::Piece) {
      Piece& one = pieces[number];
      const auto each = [&](auto what) { what(number); for (const std::size_t k : twins[number]) what(k); };
      each([&](std::size_t k) { fresh.pieces.push_back(k); });
      if (std::none_of(one.steps.begin(), one.steps.end(), [](Step s) { return s == Step::There; })) fresh.shapes = true;
      one.dark[level] = done.chunk.dark; one.solid[level] = done.chunk.solid;
      if (!one.paned && std::any_of(done.chunk.parts.begin(), done.chunk.parts.end(), [&](const StoredRoom::Part& part) { return room.materials[static_cast<std::size_t>(part.material)].surface == Surface::Glass; })) { one.paned = true; each([&](std::size_t k) { const StoredRoom::Placed* stands = room.placedAt(k); findPanes(done.chunk, stands ? *stands : StoredRoom::Placed{}); }); }
      if (!done.chunk.triangles.empty()) one.meshes[level] = window.mesh(done.chunk.corners, done.chunk.triangles);
      one.parts[level] = std::move(done.chunk.parts);
      for (const std::size_t k : twins[number]) pieces[k].parts[level] = room.parts(k, static_cast<int>(level));
      one.steps[level] = Step::There;
      bytes += done.bytes;
      return;
    }
    Shown& one = pictures[number];
    if (one.texture) window.drop(*one.texture);
    else fresh.pictures = true;
    const StoredRoom::Picture& about = room.pictures[number];
    if (done.pressed) {
      const std::vector<std::vector<std::uint8_t>>& levels = done.pressed->levels;
      one.texture = window.texture({.width = done.image.width, .height = done.image.height, .dots = about.keep == Keep::Two ? Dots::PressedPair : about.keep == Keep::One ? Dots::PressedOne : about.colour ? Dots::PressedScreen : Dots::PressedPlain, .levels = static_cast<int>(levels.size())});
      for (std::size_t k = 0; k < levels.size(); k++) window.fill(*one.texture, levels[k].data(), levels[k].size(), 0, static_cast<int>(k));
    } else {
    one.texture = window.texture({.width = done.image.width, .height = done.image.height, .dots = about.keep == Keep::Two ? Dots::Pair : about.keep == Keep::One ? Dots::One : about.colour ? Dots::Screen : Dots::Plain, .levels = 0});
    window.fill(*one.texture, done.image.dots.data(), done.image.dots.size(), 0, 0, true);
    }
    (level ? one.small : one.sharp) = Step::There;
    if (!about.widest || done.image.width >= widest(about)) one.sharp = Step::There;      // that is all of it
    bytes -= one.bytes;
    one.bytes = done.pressed ? done.bytes : done.bytes * 4 / 3;         // with its smaller copies
    bytes += one.bytes;
  }

  /** All of the better light is there: from now on it is the room's. */
  void renew() {
    if (!renewed || again || std::any_of(layers.begin(), layers.end(), [](Step one) { return one != Step::There; }) || std::any_of(old.begin(), old.end(), [](char one) { return one; })) return;
    if (renewed->lamps.size() == room.lamps.size()) { room.times = std::move(renewed->times); room.lamps = std::move(renewed->lamps); }
    fresh.samples = std::move(renewed->samples); fresh.relit = std::move(renewed->relit);
    renewed.reset();
  }

  /** The best there is of a piece for a level that is good enough: that, else a finer one, else a rougher one. -1: nothing yet. */
  int best(std::size_t number, int want) const {
    const Piece& one = pieces[room.owner(number)];
    const auto there = [&](int level) { return one.steps[static_cast<std::size_t>(level)] == Step::There; };
    for (int level = room.same(number, want); level >= 0; level--) if (there(level)) return level;
    for (int level = want + 1; level < LEVELS; level++) if (there(level)) return level;
    return -1;
  }

  bool shows(std::size_t number, const Sight& sight, const Seen& seen) const {
    const int zone = room.zoneOf[number];
    if (seen.empty() || zone < 0 || zone > room.areas) return within(room.pieces[number], sight.view);
    const std::optional<Part>& part = seen[static_cast<std::size_t>(zone)];
    return part && within(room.pieces[number], sight.view, *part);
  }

  float whole() const { return fineness.whole * std::max(room.plot[2] - room.plot[0], room.plot[3] - room.plot[1]); }

  int enough(std::size_t number, const Sight& sight) const {
    if (sight.dot <= 0) return 0;
    const float far = away(room.pieces[number], sight.at);
    if (sight.close && far < whole()) return 0;
    int level = 0;
    while (level + 1 < LEVELS && room.apart[static_cast<std::size_t>(level) + 1] < far * sight.dot * NEAR_ENOUGH * fineness.coarse) level++;
    return level;
  }

  /** Tells where a piece stands, before it is drawn. last: the one told before. */
  void stands(Picture& picture, std::size_t piece, const StoredRoom::Placed*& last) const {
    static const StoredRoom::Placed still{};
    const StoredRoom::Placed* now = room.placedAt(piece);
    if (!now) now = &still;
    if (now == std::exchange(last, now)) return;
    const struct { std::array<float, 12> to; std::int32_t lights, spare[3]; } told{now->to, now->lights, {}};
    picture.forCorners(2, &told, sizeof told);
  }

  struct Line { const StoredRoom::Part* part; std::size_t piece; int level; float far; };
  /** What is in the picture, glass or all else. */
  std::vector<Line> lines(const Sight& sight, bool glassy) const {
    std::vector<Line> all;
    const Seen seen = seenFrom(room, sight);
    for (std::size_t k = 0; k < pieces.size(); k++) {
      if (!shows(k, sight, seen)) continue;
      const int level = best(k, enough(k, sight));
      if (level < 0) continue;
      const float far = away(room.pieces[k], sight.at);
      for (const StoredRoom::Part& part : pieces[k].parts[static_cast<std::size_t>(level)])
        if ((room.materials[static_cast<std::size_t>(part.material)].surface == Surface::Glass) == glassy) all.push_back({&part, k, level, far});
    }
    return all;
  }
};

Room::Room(Window& window, const std::string& folder, const std::string& textures, const Fineness& fineness) : inside(std::make_unique<Inside>(window, folder, textures, fineness)) {
  Inside& in = *inside;
  const auto plain = [&](Dots dots, std::array<std::uint8_t, 4> dot, std::size_t bytes) { const Texture made = window.texture({.dots = dots}); window.fill(made, dot.data(), bytes); return made; };
  in.grey = plain(Dots::Screen, {130, 130, 130, 255}, 4); in.even = plain(Dots::Pair, {128, 128, 0, 0}, 2); in.middling = plain(Dots::One, {170, 0, 0, 0}, 1);
  for (const std::vector<float>& map : in.room.rowMaps) {
    in.rows.push_back(window.texture({.width = 1024, .height = 2, .dots = Dots::Numbers}));
    window.fill(in.rows.back(), map.data(), map.size() * sizeof(float));
  }
  in.light = window.texture({.width = in.room.lightWide, .height = in.room.lightRows, .dots = Dots::Plain, .form = Form::Layers, .layers = std::max(in.room.lightLayers, 1)});
  in.layers.resize(static_cast<std::size_t>(in.room.lightLayers));
  in.pieces.resize(in.room.pieces.size());
  in.twins.resize(in.pieces.size());
  for (std::size_t k = in.pieces.size() - in.room.placed.size(); k < in.pieces.size(); k++) in.twins[in.room.owner(k)].push_back(k);
  in.pictures.resize(in.room.pictures.size());
  const Camera from = start();
  update({from.view(1.6f), from.at, 0.001f, false, true});     // so the first things asked for are the right ones
  const unsigned cores = std::max(std::thread::hardware_concurrency(), 3u);
  for (unsigned k = 0; k < std::min(cores - 2, 6u); k++) in.loaders.emplace_back([this] { inside->load(); });
}

Room::~Room() {
  {
    const std::lock_guard held(inside->lock);
    inside->stop = true;
  }
  inside->news.notify_all();
  for (std::thread& one : inside->loaders) one.join();
}

const StoredRoom& Room::about() const { return inside->room; }
float Room::whole() const { return inside->whole(); }

Camera Room::start() const {
  const Vec3 way = inside->room.look - inside->room.eye;
  return {inside->room.eye, std::atan2(way.y, way.x), std::atan2(way.z, std::hypot(way.x, way.y))};
}

Vec3 Room::go(Vec3 from, Vec3 to) const {
  constexpr float GAP = 0.06f;
  const Vec3 reach = inside->room.reach;
  to = {std::clamp(to.x, -reach.x, reach.x), std::clamp(to.y, -reach.y, reach.y), std::clamp(to.z, 0.05f, reach.z)};
  const auto walled = [&](Vec3 p) {
    return std::any_of(inside->room.solids.begin(), inside->room.solids.end(), [&](const Box& b) {
      return p.x > b.low.x - GAP && p.x < b.high.x + GAP && p.y > b.low.y - GAP && p.y < b.high.y + GAP && p.z > b.low.z && p.z < b.high.z;
    });
  };
  for (float Vec3::*axis : {&Vec3::x, &Vec3::y, &Vec3::z}) {
    const float was = from.*axis;
    from.*axis = to.*axis;
    if (walled(from)) from.*axis = was;
  }
  return from;
}

const Room::News& Room::update(const Sight& sight) {
  Inside& in = *inside;
  {
    const std::lock_guard held(in.lock);
    if (in.problem) std::rethrow_exception(in.problem);

    in.fresh = {};
    std::size_t sent = 0, taken = 0;
    while (taken < in.ready.size() && (!sent || sent + in.ready[taken].bytes <= PER_FRAME)) {
      sent += in.ready[taken].bytes;
      in.take(in.ready[taken++]);
    }
    in.ready.erase(in.ready.begin(), in.ready.begin() + static_cast<std::ptrdiff_t>(taken));
    in.waiting -= sent;
    in.renew();

    const Seen seen = seenFrom(in.room, sight);
    for (Inside::Shown& one : in.pictures) one.urgent = NEVER;
    for (const int which : {in.room.around, in.room.skyMask}) if (which >= 0) in.pictures[static_cast<std::size_t>(which)].urgent = 2;
    for (const int material_ : in.others) {
      const Material& look = in.room.materials[static_cast<std::size_t>(material_)];
      for (const int which : {look.picture, look.way, look.rough}) if (which >= 0) in.pictures[static_cast<std::size_t>(which)].urgent = 0.5f;
    }
    for (std::size_t k = 0; k < in.pieces.size(); k++) {
      Inside::Piece& one = in.pieces[k];
      const Box& box = in.room.pieces[k];
      one.want = in.enough(k, sight);
      one.urgent = (away(box, sight.at) + 0.3f) / (length(box.high - box.low) + 0.05f) * (in.shows(k, sight, seen) ? 1.0f : 5.0f);
      const int level = in.best(k, one.want);
      if (level < 0) continue;
      for (const StoredRoom::Part& part : one.parts[static_cast<std::size_t>(level)]) {
        const Material& look = in.room.materials[static_cast<std::size_t>(part.material)];
        for (const int which : {look.picture, look.way, look.rough}) if (which >= 0) { float& urgent = in.pictures[static_cast<std::size_t>(which)].urgent; urgent = std::min(urgent, one.urgent); }
      }
    }
  }
  in.news.notify_all();
  return in.fresh;
}

void Room::again() {
  { const std::lock_guard held(inside->lock); inside->old.assign(inside->layers.size(), true); inside->again = true; }
  inside->news.notify_all();
}

void Room::also(std::span<const int> materials) { const std::lock_guard held(inside->lock); inside->others.assign(materials.begin(), materials.end()); }

void Room::shapes(Picture& picture, const Sight& sight, Of of, const Box* within_) const {
  const Inside& in = *inside;
  const std::lock_guard held(in.lock);
  const Seen seen = seenFrom(in.room, sight);
  const StoredRoom::Placed* last = nullptr;
  for (std::size_t k = 0; k < in.pieces.size(); k++) {
    if (!in.shows(k, sight, seen) || (within_ && !meet(in.room.pieces[k], *within_))) continue;
    const int level = in.best(k, in.enough(k, sight));
    if (level < 0) continue;
    const std::size_t at = static_cast<std::size_t>(level);
    const Inside::Piece& own = in.pieces[in.room.owner(k)];
    const std::uint32_t corners = of == Of::Dark ? own.dark[at] : own.solid[at];
    if (!corners) continue;
    in.stands(picture, k, last);
    picture.use(*own.meshes[at]);
    picture.draw(0, corners);
  }
}

void Room::material(Picture& picture, int which) const {
  const Inside& in = *inside;
  const Material& look = in.room.materials[static_cast<std::size_t>(which)];
  const Reads how = look.repeated ? Reads::Repeated : Reads::Once;
  const auto read = [&](int one, Texture other) { return Read{one < 0 ? other : in.pictures[static_cast<std::size_t>(one)].texture.value_or(other), how}; };
  const std::array all{read(look.picture, in.grey), read(look.way, in.even), read(look.rough, in.middling), Read{look.rows < 0 ? in.even : in.rows[static_cast<std::size_t>(look.rows)], Reads::Exact}};
  picture.colourTextures(6, all);
  picture.forColours(2, &look.paint, sizeof look.paint);
}

void Room::surfaces(Picture& picture, const Sight& sight, const Programs& programs, const std::function<void()>& begin) const {
  const Inside& in = *inside;
  const std::lock_guard held(in.lock);
  std::vector<Inside::Line> all = in.lines(sight, false);
  const auto surface = [&](const Inside::Line& one) { return in.room.materials[static_cast<std::size_t>(one.part->material)].surface; };
  std::sort(all.begin(), all.end(), [&](const Inside::Line& a, const Inside::Line& b) {       // as few changes as possible; what is hidden was left out already
    if (const Surface x = surface(a), y = surface(b); x != y) return x < y;
    return a.part->material != b.part->material ? a.part->material < b.part->material : a.piece < b.piece;
  });
  int last = -1; Surface now = Surface::Count; const StoredRoom::Placed* stood = nullptr;
  for (const Inside::Line& one : all) {
    if (surface(one) != now) { now = surface(one); last = -1; picture.use(programs[static_cast<std::size_t>(now)]); begin(); }
    if (one.part->material != last) material(picture, last = one.part->material);
    in.stands(picture, one.piece, stood);
    picture.use(*in.pieces[in.room.owner(one.piece)].meshes[static_cast<std::size_t>(one.level)]);
    picture.draw(one.part->from, one.part->corners);
  }
}

void Room::glass(Picture& picture, const Sight& sight, const Programs& programs, const std::function<void()>& begin) const {
  const Inside& in = *inside;
  const std::lock_guard held(in.lock);
  const std::vector<Inside::Line> all = in.lines(sight, true);
  const StoredRoom::Placed* stood = nullptr;
  for (const Surface now : {Surface::Through, Surface::Glass}) {          // first darken what is behind, then add the shine
    if (all.empty()) return;
    picture.use(programs[static_cast<std::size_t>(now)]); begin();
    for (const Inside::Line& one : all) {
      material(picture, one.part->material);
      in.stands(picture, one.piece, stood);
      picture.use(*in.pieces[in.room.owner(one.piece)].meshes[static_cast<std::size_t>(one.level)]);
      picture.draw(one.part->from, one.part->corners);
    }
  }
}

Read Room::picture(int which, Reads how) const { return {which < 0 ? inside->grey : inside->pictures[static_cast<std::size_t>(which)].texture.value_or(inside->grey), how}; }
const std::vector<Room::Pane>& Room::panes() const { return inside->panes; }
Texture Room::lightLayers() const { return inside->light; }
bool Room::lightThere(int layer) const {
  const std::lock_guard held(inside->lock);
  const std::size_t k = static_cast<std::size_t>(layer);
  return inside->layers[k] == Inside::Step::There || (!inside->old.empty() && !inside->old[k] && inside->layers[k] == Inside::Step::Asked);        // the old one, until the better one is
}

Room::State Room::state() const {
  const Inside& in = *inside;
  const std::lock_guard held(in.lock);
  State now{true, true, in.bytes};
  for (std::size_t k = 0; k < in.pieces.size(); k++) {
    if (in.best(k, 0) < 0) now.rough = false;
    if (in.pieces[in.room.owner(k)].steps[static_cast<std::size_t>(in.room.same(k, in.pieces[k].want))] != Inside::Step::There) now.fine = false;
  }
  for (const Inside::Shown& one : in.pictures) {
    if (one.urgent < NEVER && one.small != Inside::Step::There) now.rough = false;
    if (one.urgent < NEVER && one.sharp != Inside::Step::There) now.fine = false;
  }
  return now;
}

}  // namespace engine
