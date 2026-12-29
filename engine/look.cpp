#include "engine/look.h"
#include "engine/noise.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace engine {

namespace {

constexpr std::uint32_t FULL[] = {
#include "shaders/full.vert.inc"
};
constexpr std::uint32_t SOLID[] = {
#include "shaders/solid.vert.inc"
};
constexpr std::uint32_t NOTHING[] = {
#include "shaders/solid.frag.inc"
};
constexpr std::uint32_t SURFACE[] = {
#include "shaders/surface.vert.inc"
};
constexpr std::uint32_t SOLID_MOVED[] = {
#include "shaders/solid_moved.vert.inc"
};
constexpr std::uint32_t SURFACE_MOVED[] = {
#include "shaders/surface_moved.vert.inc"
};
constexpr std::uint32_t MARK_AT[] = {
#include "shaders/mark.vert.inc"
};
constexpr std::uint32_t MARK[] = {
#include "shaders/mark.frag.inc"
};
constexpr std::uint32_t POINTS_AT[] = {
#include "shaders/points.vert.inc"
};
constexpr std::uint32_t POINTS[] = {
#include "shaders/points.frag.inc"
};
constexpr std::uint32_t BLADES[] = {
#include "shaders/lawn.vert.inc"
};
#include "shaders/surfaces.inc"
constexpr std::uint32_t FAR[] = {
#include "shaders/far.frag.inc"
};
constexpr std::uint32_t UNFOLD[] = {
#include "shaders/unfold.frag.inc"
};
constexpr std::uint32_t LIGHT[] = {
#include "shaders/light.frag.inc"
};
constexpr std::uint32_t OUTSIDE[] = {
#include "shaders/outside.frag.inc"
};
constexpr std::uint32_t EARLY[] = {
#include "shaders/early.frag.inc"
};
constexpr std::uint32_t SHADOWS[] = {
#include "shaders/shadows.frag.inc"
};
constexpr std::uint32_t CALM[] = {
#include "shaders/calm.frag.inc"
};
constexpr std::uint32_t ROUGHEN[] = {
#include "shaders/roughen.frag.inc"
};
constexpr std::uint32_t CREASES[] = {
#include "shaders/creases.frag.inc"
};
constexpr std::uint32_t EVEN[] = {
#include "shaders/even.frag.inc"
};
constexpr std::uint32_t PLAINLY[] = {
#include "shaders/plainly.frag.inc"
};
constexpr std::uint32_t MIST[] = {
#include "shaders/mist.frag.inc"
};
constexpr std::uint32_t SHRINK[] = {
#include "shaders/shrink.frag.inc"
};
constexpr std::uint32_t FINISH[] = {
#include "shaders/finish.frag.inc"
};
constexpr std::uint32_t SMOOTH[] = {
#include "shaders/smooth.frag.inc"
};
constexpr std::uint32_t LARGER[] = {
#include "shaders/larger.frag.inc"
};

constexpr std::size_t ZONES = 9, BULBS = 24, KINDS = 8;     // as in the shaders
constexpr int ACROSS = 5;                         // lamps side by side in their picture
constexpr int LEVELS = 6;                         // smaller copies of what is reflected, each more blurred
constexpr std::size_t MIST_LAMPS = 6;
constexpr int SHEETS = 4, SLOTS = SHEETS * 4;    // shadows that are worked out before the colours, see shadows.frag
constexpr std::array MOVING{Surface::Scan, Surface::Plain, Surface::Paint, Surface::Board, Surface::Art, Surface::Worn, Surface::Glass, Surface::Through};       // after all others in SURFACES
constexpr int SPOT = 40;                          // the first of the numbers spots have among the lamps
constexpr int BEAM = 2048;                       // how many dots wide a beam sees the room
constexpr float NEAR_SUN = 4;                     // metres the finer picture of the sun covers

/** What stands in the light and moves, and beams: the same as in shadows.frag. */
struct Moved { std::array<Mat4, 2> view; std::array<std::array<float, 4>, 2> at, way, edge; std::array<std::array<float, 4>, Movers::SPOTS> spotAt, spotWay, spotEdge; std::array<float, 4> all; std::array<std::array<float, 4>, Movers::DARK> dark; std::int32_t many; float spare[3]; };
struct Sways { std::array<std::array<float, 4>, Movers::SWAYS> at, by; std::int32_t many; float spare[3]; };
constexpr Sways STILL{};
struct Bulbs { std::array<std::array<float, 4>, BULBS> at, light, low, high, from, to, axis; float least; std::int32_t many; float paneShare, spare; std::array<Mat4, Movers::BEAMS> sees; std::array<std::array<float, 4>, BULBS> way, edge; std::array<float, 4> pane, low_, high_; Mat4 mirrors; std::array<std::array<float, 4>, 3> curve; std::array<std::array<float, 4>, 2> backLow, backHigh, back; };

std::array<float, 4> four(Vec3 v, float w = 0) { return {v.x, v.y, v.z, w}; }
float lum(Vec3 c) { return 0.21f * c.x + 0.72f * c.y + 0.07f * c.z; }

/** The six sides of a cube as they are stored: ahead, to the right and down. */
struct Side { Vec3 ahead, right, down; };
constexpr std::array<Side, 6> SIDES{{{{1, 0, 0}, {0, 0, -1}, {0, -1, 0}}, {{-1, 0, 0}, {0, 0, 1}, {0, -1, 0}}, {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}},
  {{0, -1, 0}, {1, 0, 0}, {0, 0, -1}}, {{0, 0, 1}, {1, 0, 0}, {0, -1, 0}}, {{0, 0, -1}, {-1, 0, 0}, {0, -1, 0}}}};
Eye eyeOf(Vec3 at, std::size_t side) { return {at, SIDES[side].ahead, SIDES[side].right, SIDES[side].down * -1}; }

}  // namespace

/** The same as in scene.glsl. */
struct Look::Scene {
  Mat4 view;
  Vec3 eye; float upward;
  Vec3 skyOut; float lampOut;
  float screen[2]; float squeeze, aoOn;
  float usualLight, usualOut, outPart, glowPart;
  float wet, rainNow, moment, roomReady;
  std::int32_t roomMany, roomAreas, roomOnly, lightRows;
  Vec3 sunWay; float sunSoft;
  Vec3 sunColour; float sunOn;
  float sunDeep, sunWide, sunFine, roomLevels;
  Mat4 sunView;
  std::array<float, 4> groundBox;
  std::array<std::array<float, 4>, ZONES> roomLow, roomHigh, roomEye;
  std::array<std::array<float, 4>, StoredRoom::VOIDS> roomVoid;
  std::array<float, 4> rained;
  std::array<std::array<float, 4>, KINDS> shining;
  std::array<float, 4> sunNear;
};

Look::Look(Window& window_, Room& room_, Daylight& daylight_, const Detail& detail_)
    : window(window_), room(room_), daylight(daylight_), about(room_.about()), detail(detail_), lawn(window_, room_) {
  if (about.zones.size() > ZONES) throw std::runtime_error("the room has more parts than the engine can light");
  if (about.lamps.size() > BULBS) throw std::runtime_error("the room has more lamps than the engine can light");
  using Corners = Drawn::Corners; using Hidden = Drawn::Hidden; using Over = Drawn::Over;
  const auto passOver = [&](std::span<const std::uint32_t> code, Dots dots, int textures) { return window.program(FULL, code, {.dots = dots, .colourTextures = textures, .cornerValues = 0}); };

  for (std::size_t k = 0; k < static_cast<std::size_t>(Surface::Count); k++) {
    const Surface one = static_cast<Surface>(k);
    const bool glassy = one == Surface::Glass || one == Surface::Through, blades = one == Surface::Lawn;
    for (const bool less : {false, true}) (less ? lean : programs)[k] = less && glassy ? programs[k] : window.program(blades ? std::span<const std::uint32_t>(BLADES) : std::span<const std::uint32_t>(SURFACE), SURFACES[k + (less ? static_cast<std::size_t>(Surface::Count) : 0)], {.corners = blades ? Corners::Triangles : Corners::Mesh,
      .over = one == Surface::Through ? Over::Tint : one == Surface::Glass ? Over::Add : Over::Replace, .hidden = blades ? Hidden::Drawn : Hidden::Kept, .depth = true,
      .samples = glassy ? 1 : detail.samples, .cornerTextures = blades ? 5 : 1, .colourTextures = glassy ? 15 : 14, .cornerValues = blades ? 2 : 3, .colourValues = 3});
  }
  for (std::size_t k = 0; k < MOVING.size(); k++) {
    const Surface one = MOVING[k];
    const bool glassy = one == Surface::Glass || one == Surface::Through;
    moves[static_cast<std::size_t>(one)] = window.program(SURFACE_MOVED, SURFACES[2 * static_cast<std::size_t>(Surface::Count) + k], {.corners = Corners::Mesh, .over = one == Surface::Through ? Over::Tint : one == Surface::Glass ? Over::Add : Over::Replace,
      .hidden = Hidden::Kept, .depth = true, .samples = glassy ? 1 : detail.samples, .colourTextures = glassy ? 15 : 14, .cornerValues = 2, .colourValues = 3});
  }
  movedOnly = window.program(SOLID_MOVED, NOTHING, {.corners = Corners::Mesh, .hidden = Hidden::Drawn, .colour = false, .depth = true, .cornerValues = 2, .colourValues = 0});
  movedEarly = window.program(SOLID_MOVED, EARLY, {.corners = Corners::Mesh, .hidden = Hidden::Drawn, .depth = true, .dots = Dots::Way, .cornerValues = 2});
  movedBlind = window.program(SOLID_MOVED, NOTHING, {.corners = Corners::Mesh, .hidden = Hidden::Drawn, .depth = true, .blind = true, .samples = detail.samples, .cornerValues = 2, .colourValues = 0});
  mark = window.program(MARK_AT, MARK, {.over = Over::Cover, .hidden = Hidden::Kept, .depth = true});
  dotted = window.program(POINTS_AT, POINTS, {.corners = Corners::Triangles, .over = Over::Cover, .hidden = Hidden::Kept, .depth = true, .cornerTextures = 1});
  solidOnly = window.program(SOLID, NOTHING, {.corners = Corners::Mesh, .hidden = Hidden::Drawn, .colour = false, .depth = true, .cornerValues = 3, .colourValues = 0});
  solidEarly = window.program(SOLID, EARLY, {.corners = Corners::Mesh, .hidden = Hidden::Drawn, .depth = true, .dots = Dots::Way, .cornerValues = 3});
  shadows = window.program(FULL, SHADOWS, {.dots = Dots::Plain, .layers = SHEETS, .colourTextures = 9, .cornerValues = 0, .colourValues = 4});
  calm = window.program(FULL, CALM, {.dots = Dots::Plain, .layers = SHEETS, .colourTextures = 3, .cornerValues = 0});
  solidBlind = window.program(SOLID, NOTHING, {.corners = Corners::Mesh, .hidden = Hidden::Drawn, .depth = true, .blind = true, .samples = detail.samples, .cornerValues = 3, .colourValues = 0});
  far = window.program(SOLID, FAR, {.corners = Corners::Mesh, .hidden = Hidden::Drawn, .depth = true, .dots = Dots::Far, .cornerValues = 3});
  outside = window.program(FULL, OUTSIDE, {.hidden = Hidden::Kept, .depth = true, .samples = detail.samples, .colourTextures = 3, .cornerValues = 0});
  unfold = window.program(FULL, UNFOLD, {.dots = Dots::Far, .colourTextures = 1, .cornerValues = 0, .colourValues = 0});
  light = passOver(LIGHT, Dots::Light, 2); roughen = passOver(ROUGHEN, Dots::Light, 1); creases = window.program(FULL, CREASES, {.dots = Dots::One, .colourTextures = 1, .cornerValues = 0, .colourValues = 2}); even = passOver(EVEN, Dots::One, 2);
  plainly = passOver(PLAINLY, Dots::Light, 1); misty = passOver(MIST, Dots::Light, 4); shrink = passOver(SHRINK, Dots::Light, 1); finish = passOver(FINISH, Dots::Window, 4); smooth = passOver(SMOOTH, Dots::Window, 1); larger = passOver(LARGER, Dots::Window, 1);

  noise = makeNoise(window);
  soft = window.texture({.width = about.lightWide, .height = about.lightRows * 3, .dots = Dots::Light, .drawn = true});
  softBefore = window.texture({.width = about.lightWide, .height = about.lightRows * 3, .dots = Dots::Light, .drawn = true});
  ground = window.texture({.width = about.groundWide, .height = about.groundHigh, .dots = Dots::Pair});
  const std::vector<std::uint8_t> open_ = about.ground();
  window.fill(ground, open_.data(), 2 * static_cast<std::size_t>(about.groundWide) * static_cast<std::size_t>(about.groundHigh));
  const std::vector<std::uint8_t> dark = about.shadeWide ? about.shade() : std::vector<std::uint8_t>{255};
  shade = window.texture({.width = std::max(about.shadeWide, 1), .height = std::max(about.shadeHigh, 1), .dots = Dots::One});
  window.fill(shade, dark.data(), dark.size());
  fading.shade = dark; fading.ground = open_;
  sun = window.texture({.width = detail.sun, .height = detail.sun, .dots = Dots::Depth});
  sunNear = window.texture({.width = detail.sunNear, .height = detail.sunNear, .dots = Dots::Depth});
  sunStill = window.texture({.width = detail.sunNear, .height = detail.sunNear, .dots = Dots::Depth});
  for (Texture& one : beamEach) one = window.texture({.width = 1, .height = 1, .dots = Dots::Depth});       // large once there is a beam
  const int lamps = static_cast<int>(about.lamps.size());
  bulbs = window.texture({.width = detail.lamp * ACROSS, .height = detail.lamp * ((lamps + static_cast<int>(FIRES) + ACROSS - 1) / ACROSS), .dots = Dots::Far, .drawn = true});
  bulbCube = window.texture({.width = detail.lamp, .height = detail.lamp, .dots = Dots::Far, .form = Form::Cubes, .layers = 6, .drawn = true});
  bulbDepth = window.texture({.width = detail.lamp, .height = detail.lamp, .dots = Dots::Depth});
  raw = window.texture({.width = detail.reflection, .height = detail.reflection, .dots = Dots::Light, .form = Form::Cubes, .layers = 6, .levels = 0, .drawn = true});
  rawPainted = window.texture({.width = detail.reflection, .height = detail.reflection, .dots = Dots::Light, .drawn = true, .samples = detail.samples});
  rawFlat = window.texture({.width = detail.reflection, .height = detail.reflection, .dots = Dots::Light, .drawn = true});
  rawDepth = window.texture({.width = detail.reflection, .height = detail.reflection, .dots = Dots::Depth, .samples = detail.samples});
  rooms = window.texture({.width = detail.reflection, .height = detail.reflection, .dots = Dots::Light, .form = Form::Cubes, .layers = static_cast<int>(ZONES) * 6, .levels = LEVELS + 1, .drawn = true});
  bulbStates.resize(about.lamps.size());
  zones.resize(about.zones.size());
}

void Look::fit() {
  const int across = std::max(window.width(), 2), down = std::max(window.height(), 2);
  if (across == fullWide && down == fullHigh) return;
  const float part_ = std::min(std::sqrt(static_cast<float>(detail.dots) / (static_cast<float>(across) * static_cast<float>(down))), 1.0f);
  const auto less = [&](int all) { return std::max(static_cast<int>(std::lround(static_cast<float>(all) * part_)), 2); };
  const int w = less(across), h = less(down);
  if (wide) {
    if (fullWide != wide || fullHigh != high) window.drop(whole);
    for (const Texture one : {painted, paintedDepth, resolved, early, facing, known, knownRaw, knownRough, knownEven, creased, evened, open, fogged, shown, last, mirrorPainted, mirrorDepth, mirrored}) window.drop(one);
    for (const Texture one : glows) window.drop(one);
  }
  wide = w; high = h; fullWide = across; fullHigh = down;
  if (w != across || h != down) whole = window.texture({.width = across, .height = down, .dots = Dots::Window, .drawn = true});
  const auto sheet = [&](Dots dots, int part = 1, int samples = 1) { return window.texture({.width = std::max(w / part, 1), .height = std::max(h / part, 1), .dots = dots, .drawn = true, .samples = samples}); };
  painted = sheet(Dots::Light, 1, detail.samples); paintedDepth = sheet(Dots::Depth, 1, detail.samples);
  resolved = sheet(Dots::Light); early = sheet(Dots::Depth); facing = sheet(Dots::Way); creased = sheet(Dots::One, 2); evened = sheet(Dots::One);
  open = sheet(Dots::Light); fogged = sheet(Dots::Light); shown = sheet(Dots::Window); last = sheet(Dots::Window);
  const int half = detail.panes ? 2 : std::max(w, h);
  mirrorPainted = sheet(Dots::Light, half, detail.samples); mirrorDepth = sheet(Dots::Depth, half, detail.samples); mirrored = sheet(Dots::Light, half);
  const auto sheets = [&](int part) { return window.texture({.width = std::max(w / part, 1), .height = std::max(h / part, 1), .dots = Dots::Plain, .form = Form::Layers, .layers = SHEETS, .drawn = true}); };
  known = sheets(1); knownRaw = sheets(1); knownRough = sheets(2); knownEven = sheets(2);
  for (std::size_t k = 0; k < glows.size(); k++) glows[k] = sheet(Dots::Light, 2 << k);
}

Look::Lens Look::lensOf(const Eye& eye) { return {four(eye.at, eye.near), four(eye.ahead), four(eye.right), four(eye.up)}; }

/** What came in changes shadows and reflections. */
void Look::take(const Room::News& news) {
  if (news.light) mixed = false;
  if (!news.pieces.empty()) sunStale = true;
  for (const std::size_t piece : news.pieces) for (std::size_t k = 0; k < bulbStates.size(); k++) {
    const Lamp& one = about.lamps[k];
    const Box& way = one.reach;
    const Box all{{std::min(way.low.x, one.at.x), std::min(way.low.y, one.at.y), std::min(way.low.z, one.at.z)}, {std::max(way.high.x, one.at.x), std::max(way.high.y, one.at.y), std::max(way.high.z, one.at.z)}};
    if (meet(about.pieces[piece], all)) bulbStates[k].stale = true;
  }
  if (news.relit) {                               // it fades in: what is there stays until then
    std::swap(soft, softBefore);
    fading.part = 0; fading.step = 0; fading.shadeTo = news.relit->shade; fading.groundTo = news.relit->ground;
    mixed = false;
    for (Bulb& one : bulbStates) one.stale = true;                // where their light comes from is known better now
  }
  const LightNow& light_ = daylight.now();
  const auto differs = [](float a, float b) { return std::abs(a - b) > 0.02f * std::max(std::abs(a), std::abs(b)); };
  if (news.shapes || news.pictures || news.light || !news.samples.empty() || differs(day, light_.usualLight) || differs(lamp, light_.usualOut) || differs(outer, lum(light_.sunColour) + light_.outer)) {
    for (Zone& one : zones) one.stale = true;
    day = light_.usualLight; lamp = light_.usualOut; outer = lum(light_.sunColour) + light_.outer;
  }
}

/** Better light comes slowly over what was there. The two pictures of shade are small enough to be mixed here, some times on the way. */
void Look::fade(float seconds) {
  constexpr float LONG = 1.5f; constexpr int STEPS = 24;
  if (fading.part >= 1) return;
  fading.part = std::min(1.0f, fading.part + seconds / LONG);
  mixed = false;
  const int due = static_cast<int>(fading.part * STEPS), left = STEPS - fading.step;
  if (due > fading.step) {
    const auto nearer = [&](std::vector<std::uint8_t>& now_, const std::vector<std::uint8_t>& to, Texture into) {
      if (now_.size() != to.size()) return;
      const int much = (due - fading.step) * 256 / left;
      for (std::size_t k = 0; k < to.size(); k++) now_[k] = static_cast<std::uint8_t>(now_[k] + ((to[k] - now_[k]) * much) / 256);
      window.fill(into, now_.data(), now_.size());
    };
    nearer(fading.shade, fading.shadeTo, shade); nearer(fading.ground, fading.groundTo, ground);
    fading.step = due;
  }
  if (fading.part < 1) return;
  for (Zone& one : zones) one.stale = true;
  fading.shadeTo = {}; fading.groundTo = {};
}

void Look::mixLight(Frame& frame) {
  const LightNow& light_ = daylight.now();
  const auto same = [](const std::array<Vec3, CHANNELS>& a, const std::array<Vec3, CHANNELS>& b) { return std::memcmp(&a, &b, sizeof a) == 0; };
  if (mixed && same(mixedDay, light_.day) && same(mixedBulbs, light_.bulbs)) return;
  mixed = true; mixedDay = light_.day; mixedBulbs = light_.bulbs;
  struct { std::array<std::int32_t, 4> size; std::array<std::array<float, 4>, CHANNELS> day, bulbs, panes; std::array<float, 4> share; } told{{about.lightRows, about.channels, about.lightLayers - about.channels, 0}, {}, {}, {}, {fading.part * fading.part * (3 - 2 * fading.part), 0, 0, 0}};
  const std::size_t own = static_cast<std::size_t>(about.channels), all = static_cast<std::size_t>(about.lightLayers);
  for (std::size_t k = own; k < all; k++) if (room.lightThere(static_cast<int>(k))) told.panes[k - own] = four(light_.day[k - own]);
  for (std::size_t k = 0; k < own; k++) if (room.lightThere(static_cast<int>(k))) { told.day[k] = four(light_.day[k]); told.bulbs[k] = four(light_.bulbs[k]); }
  frame.draw({.colour = soft, .clear = {{0, 0, 0, 1}}}, [&](Picture& picture) {
    picture.use(light);
    const std::array read{Read{room.lightLayers(), Reads::Exact}, Read{softBefore, Reads::Exact}};
    picture.colourTextures(0, read);
    picture.forColours(0, &told, sizeof told);
    picture.draw(4);
  });
}

/** The plot as the sun sees it. */
void Look::sunShadow(Frame& frame) {
  const LightNow& light_ = daylight.now();
  if (!light_.sunOn) return;
  const Vec3 turned = light_.sunWay - sunDrawn;
  const bool other = !sunThere || dot(turned, turned) > 1e-9f;
  if (sunWait > 0) sunWait--;
  if (!other && (!sunStale || sunWait > 0)) return;
  sunStale = false; sunWait = 8; sunThere = true; sunDrawn = light_.sunWay;       // while pieces come in, not for each of them
  const Vec3 way = unit(light_.sunWay), right = unit(std::abs(way.z) > 0.999f ? cross(way, {1, 0, 0}) : cross(way, {0, 0, 1})), up = cross(right, way);
  const float x0 = about.plot[0], y0 = about.plot[1], x1 = about.plot[2], y1 = about.plot[3];
  const Vec3 middle{(x0 + x1) / 2, (y0 + y1) / 2, about.top / 2};
  float side = 0, near = 1e9f, farthest = -1e9f;
  for (const float x : {x0 - 1, x1 + 1}) for (const float y : {y0 - 1, y1 + 1}) for (const float z : {0.0f, about.top}) {
    const Vec3 off = Vec3{x, y, z} - middle;
    side = std::max({side, std::abs(dot(off, right)), std::abs(dot(off, up))});
    near = std::min(near, dot(off, way)); farthest = std::max(farthest, dot(off, way));
  }
  near -= 0.5f; farthest += 0.5f;
  sunDeep = farthest - near; sunWide = side * 2;
  const Vec3 x = right * (1 / side), y = up * (1 / side), z = way * (1 / sunDeep);
  const float dx = -dot(x, middle), dy = -dot(y, middle), dz = (-dot(way, middle) - near) / sunDeep;
  const Mat4 drawn{{x.x, y.x, -z.x, 0, x.y, y.y, -z.y, 0, x.z, y.z, -z.z, 0, dx, dy, 1 - dz, 1}};      // nearer is more, as everywhere
  sunDrawnView = drawn; nearBox = {};
  sunView.m = {x.x, -y.x, z.x, 0, x.y, -y.y, z.y, 0, x.z, -y.z, z.z, 0, dx, -dy, dz, 1};               // to its dots, from the top, and how far
  frame.draw({.depth = sun, .clearDepth = true, .keepDepth = true}, [&](Picture& picture) {
    picture.use(solidOnly);
    picture.forCorners(0, &drawn, sizeof drawn);
    picture.forCorners(1, &STILL, sizeof STILL);
    room.shapes(picture, {drawn, middle, 0}, Room::Of::Solid);
  });
}

/** And once more only what is close by, much finer: shadows of small things have edges of a millimetre. Drawn anew when one has moved on. */
void Look::sunClose(Frame& frame, Vec3 middle) {
  if (!daylight.now().sunOn || !sunThere) return;
  if (nearBox[2] > 0 && length(middle - nearAt) < NEAR_SUN * 0.12f) return;
  nearAt = middle;
  const float times = sunWide / NEAR_SUN, dots = static_cast<float>(detail.sunNear), step_ = 1 / (times * dots);
  if (times <= 1) return;
  const auto& m = sunDrawnView.m;
  const auto snapped = [&](float v) { return std::round(v / step_) * step_; };        // on its own dots, so nothing shimmers
  const float u = snapped((m[0] * middle.x + m[4] * middle.y + m[8] * middle.z + m[12]) * 0.5f + 0.5f), v = snapped(0.5f - (m[1] * middle.x + m[5] * middle.y + m[9] * middle.z + m[13]) * 0.5f);
  Mat4 near = sunDrawnView;
  const float cx = u * 2 - 1, cy = 1 - v * 2;
  for (const std::size_t k : {0u, 4u, 8u, 12u}) { near.m[k] = (near.m[k] - (k == 12 ? cx : 0)) * times; near.m[k + 1] = (near.m[k + 1] - (k == 12 ? cy : 0)) * times; }
  sunNearView = near; sunFresh = true;
  frame.draw({.depth = sunStill, .clearDepth = true, .keepDepth = true}, [&](Picture& picture) {
    picture.use(solidOnly);
    picture.forCorners(0, &near, sizeof near);
    picture.forCorners(1, &STILL, sizeof STILL);
    room.shapes(picture, {near, middle, 0}, Room::Of::Solid);
  });
  nearBox = {u, v, times, dots};
}

/** What moves goes into the sun's finer picture on top of all that stays, so that only this little is drawn anew. */
void Look::movedShadow(Frame& frame) {
  const bool some = movers && !movers->all.empty();
  if (nearBox[2] <= 0 || (!sunFresh && !(some && movers->moved))) return;
  sunFresh = false;
  frame.copy(sunStill, sunNear, 0);
  if (some) frame.draw({.depth = sunNear, .keepDepth = true}, [&](Picture& picture) {
    picture.use(movedOnly);
    picture.forCorners(0, &sunNearView, sizeof sunNearView);
    movers->shapes(picture, sunNearView);
  });
}

/** What beams see, for their shadows. */
void Look::beamShadow(Frame& frame) {
  if (!movers) return;
  beamTurn = !beamTurn;
  for (std::size_t k = 0; k < std::min(movers->beams.size(), Movers::BEAMS); k++) {
    // One of the two in each picture, unless it is somewhere else. The light itself moves along with what it sees.
    Movers::Beam& one = movers->beams[k];
    const bool was = beamDrawn[k].has_value();
    if (one.light.x <= 0) { beamDrawn[k].reset(); continue; }
    if (was && beamTurn != (k == 1) && length(one.at - beamDrawn[k]->at) < 0.05f) { const Vec3 light_ = one.light; one = *beamDrawn[k]; one.light = light_; continue; }
    beamDrawn[k] = one;
    if (!beamsMade) { beamsMade = true; for (Texture& each : beamEach) { window.drop(each); each = window.texture({.width = BEAM, .height = BEAM, .dots = Dots::Depth}); } }
    const Mat4 view = beamView[k] = viewOf({one.at, one.way, cross(one.way, one.up) * one.wide, one.up * one.wide, one.near});
    frame.draw({.depth = beamEach[k], .clearDepth = true, .keepDepth = true}, [&](Picture& picture) {
      picture.use(solidOnly);
      picture.forCorners(0, &view, sizeof view);
      tellSways(picture);
      room.shapes(picture, {view, one.at, 2 * one.wide / static_cast<float>(BEAM)}, Room::Of::Solid);
      picture.use(movedOnly);
      picture.forCorners(0, &view, sizeof view);
      movers->shapes(picture, view, true);
    });
  }
}

void Look::tellSways(Picture& picture) const {
  Sways told{};
  if (movers) for (const Movers::Sway& one : movers->sways) if (told.many < static_cast<std::int32_t>(Movers::SWAYS)) { const std::size_t k = static_cast<std::size_t>(told.many++); told.at[k] = four(one.pivot, one.wide); told.by[k] = {one.x, one.y, one.low, 0}; }
  picture.forCorners(1, &told, sizeof told);
}

void Look::moving(Picture& picture, const Scene& told, bool glass) const {
  if (movers) movers->surfaces(picture, room, told.view, glass, [&](Surface now_) { picture.use(moves[static_cast<std::size_t>(now_)]); begin(picture, told, false, !glass); });
}

void Look::marks(Picture& picture, const Mat4& view) const {
  if (!movers || movers->marks.empty()) return;
  picture.use(mark);
  for (const Movers::Mark& one : movers->marks) {
    const struct { Mat4 view; std::array<float, 4> middle, right, up; } where{view, four(one.at), four(one.right), four(one.up)};
    const struct { std::array<float, 4> colour; float size, spins, turned, seen; } how{four(one.colour), length(one.right), static_cast<float>(one.kind), one.turned, one.seen};
    picture.forCorners(0, &where, sizeof where);
    picture.forColours(0, &how, sizeof how);
    picture.draw(4);
  }
}

/** The dots of a cloud, all at once. As bright as the picture is exposed. */
void Look::points(Picture& picture, const Mat4& view, const Eye& eye, float exposure) const {
  if (!movers || !movers->cloud || !movers->cloud->many()) return;
  const Cloud& cloud = *movers->cloud;
  picture.use(dotted);
  const std::array from{Read{cloud.texture(), Reads::Exact}};
  picture.cornerTextures(0, from);
  const float across = 2 / static_cast<float>(wide), down = 2 / static_cast<float>(high), fine = std::max(static_cast<float>(high) / 1080, 1.0f) * 1.7f;
  const struct { Mat4 view; std::array<float, 4> from, eye, size; } where{view, four(cloud.from, cloud.far), four(eye.at, 0.04f), {cloud.large / length(eye.right), cloud.large / length(eye.up), fine * across, fine * down}};
  picture.forCorners(0, &where, sizeof where);
  const struct { float bright, spare[3]; } how{0.9f / std::max(exposure, 1e-6f), {}};
  picture.forColours(0, &how, sizeof how);
  picture.draw(static_cast<std::uint32_t>(cloud.many()) * 6);
}

/** How far a lamp sees in every way: one of those that need it, the nearest first. Until then it gives no light. */
void Look::lampShadow(Frame& frame, Vec3 eye) {
  const LightNow& light_ = daylight.now();
  int best = -1; float least = 1e9f;
  for (std::size_t k = 0; k < bulbStates.size(); k++) {
    const Lamp& one = about.lamps[k];
    if (!bulbStates[k].stale || lum(light_.bulbs[static_cast<std::size_t>(1 + about.suns + one.group)]) <= 0) continue;
    const float off = length(one.at - eye) + (bulbStates[k].drawn ? 100 : 0);
    if (off < least) { least = off; best = static_cast<int>(k); }
  }
  if (best < 0) return;
  const Lamp& one = about.lamps[static_cast<std::size_t>(best)];
  Bulb& state = bulbStates[static_cast<std::size_t>(best)];
  if (!state.drawn && std::none_of(bulbStates.begin(), bulbStates.end(), [](const Bulb& each) { return each.drawn; })) frame.draw({.colour = bulbs, .clear = {{0, 0, 0, 0}}}, [](Picture&) {});
  const Box& way = one.reach;
  const Box all{{std::min(way.low.x, one.at.x) - 0.12f, std::min(way.low.y, one.at.y) - 0.12f, std::min(way.low.z, one.at.z) - 0.12f}, {std::max(way.high.x, one.at.x) + 0.12f, std::max(way.high.y, one.at.y) + 0.12f, std::max(way.high.z, one.at.z) + 0.12f}};
  farFrom(frame, one.at, all, best);
  state = {false, true};
}

void Look::farFrom(Frame& frame, Vec3 at, const Box& all, int place) {
  for (std::size_t side = 0; side < 6; side++) {
    Eye from = eyeOf(at, side);
    from.near = 0.004f;
    const Mat4 view = viewOf(from);
    frame.draw({.colour = bulbCube, .depth = bulbDepth, .layer = static_cast<int>(side), .clear = {{1000, 1000, 1000, 1}}, .clearDepth = true}, [&](Picture& picture) {
      picture.use(far);
      picture.forCorners(0, &view, sizeof view);
      picture.forCorners(1, &STILL, sizeof STILL);
      const auto lamp_ = four(at);
      picture.forColours(0, &lamp_, sizeof lamp_);
      room.shapes(picture, {view, at, 2.0f / static_cast<float>(detail.lamp)}, Room::Of::Dark, &all);
    });
  }
  frame.draw({.colour = bulbs, .area = {place % ACROSS * detail.lamp, place / ACROSS * detail.lamp, detail.lamp, detail.lamp}}, [&](Picture& picture) {
    picture.use(unfold);
    const Read from{bulbCube, Reads::Exact};
    picture.colourTextures(0, {&from, 1});
    picture.draw(4);
  });
}

/** Fires as lamps: where they are now, how bright, and their shadows, anew each time since flames move. */
void Look::burn(Frame& frame, float seconds) {
  const LightNow& light_ = daylight.now();
  const float least = 0.025f * light_.usualLight;
  for (Fire& one : fires) one.seen = false;
  if (shows) for (const Effects::Gives& now_ : shows->gives()) {
    if (lum(now_.light) < 0.5f * least) continue;                // nobody would see it
    Fire* its = nullptr;
    for (Fire& one : fires) if (one.one == now_.one) its = &one;
    if (!its) for (Fire& one : fires) if (one.one < 0) { its = &one; break; }
    if (!its) continue;
    if (its->one < 0) { *its = {}; its->one = now_.one; its->at = now_.at; }
    its->seen = true;
    its->at += (now_.at - its->at) * std::min(seconds * 12, 1.0f);
    its->light = now_.light; its->wide = std::clamp(now_.wide, 0.02f, 0.3f);
    its->reach = std::clamp(std::sqrt(lum(now_.light) / (3.14159f * std::max(least, 1e-6f))), 0.5f, 14.0f);
    const float before = its->burns;
    its->burns += seconds;
    its->zone = daylight.zoneAt(its->at);
    its->back = {};
    const int yard = static_cast<int>(about.zones.size()) - 1;
    if (its->zone >= 0 && its->zone < yard) {
      // As in a hollow ball: its light goes round until it is taken up. How much of it walls and things throw back is a guess: a little under half, more of red.
      const Box& box = about.zones[static_cast<std::size_t>(its->zone)].box; const Vec3 size = box.high - box.low;
      const float round = 2 * (size.x * size.y + size.x * size.z + size.y * size.z);
      const auto thrown = [round](float given, float part) { return 4 * given * part / (round * (1 - part)); };
      its->back = {thrown(its->light.x, 0.48f), thrown(its->light.y, 0.44f), thrown(its->light.z, 0.38f)};
    }
    if (before < 1.5f && its->burns >= 1.5f && its->zone >= 0) zones[static_cast<std::size_t>(its->zone)].stale = true;         // by now it burns well: that is what shines in things there
    const Vec3 far_{its->reach, its->reach, its->reach};
    farFrom(frame, its->at, {its->at - far_, its->at + far_}, static_cast<int>(about.lamps.size() + static_cast<std::size_t>(its - fires.data())));
  }
  for (Fire& one : fires) if (one.one >= 0 && !one.seen) { if (one.zone >= 0) zones[static_cast<std::size_t>(one.zone)].stale = true; one = {}; }
}

float Look::firelight(Vec3 eye) const {
  float all = 0;
  for (const Fire& one : fires) if (one.one >= 0) {
    const Vec3 off = one.at - eye;
    all += (one.zone == daylight.zoneAt(eye) ? 1.0f : 0.15f) * BRIGHT * (lum(one.light) / (dot(off, off) + 2) * 0.15f + lum(one.back) * 1.5f);
  }
  return all;
}

/** Where its picture from above lies: a corner, and how much of it is one metre. */
std::array<float, 4> Look::groundBox() const {
  return {about.plot[0], about.plot[1], 1 / (static_cast<float>(about.groundWide) * about.groundSide), 1 / (static_cast<float>(about.groundHigh) * about.groundSide)};
}

/** For the shaders: always as many, those left over with nothing in them. */
static std::array<std::array<float, 4>, StoredRoom::VOIDS> voidsOf(const StoredRoom& room) {
  std::array<std::array<float, 4>, StoredRoom::VOIDS> all;
  all.fill({1000, 1000, -1000, -1000});
  std::copy(room.voids.begin(), room.voids.end(), all.begin());
  return all;
}

Look::Scene Look::scene(const Sight& sight) const {
  const LightNow& light_ = daylight.now();
  Scene told{};
  told.view = sight.view; told.eye = sight.at; told.upward = -1;
  told.skyOut = light_.skyOut; told.lampOut = light_.lampOut;
  told.screen[0] = static_cast<float>(wide); told.screen[1] = static_cast<float>(high); told.squeeze = light_.exposure; told.aoOn = 1;
  told.usualLight = light_.usualLight; told.usualOut = light_.usualOut; told.outPart = light_.outer; told.glowPart = light_.glow;
  told.wet = light_.air.wet; told.rainNow = light_.air.rain; told.moment = now; told.roomReady = 1;
  told.roomMany = static_cast<std::int32_t>(about.zones.size()); told.roomAreas = about.areas; told.roomOnly = -1; told.lightRows = about.lightRows;
  told.sunWay = light_.sunWay; told.sunSoft = light_.sunSoft; told.sunColour = light_.sunColour; told.sunOn = light_.sunOn;
  told.sunDeep = sunDeep; told.sunWide = sunWide; told.sunFine = static_cast<float>(detail.sun); told.roomLevels = LEVELS; told.sunView = sunView;
  told.groundBox = groundBox();
  for (std::size_t k = 0; k < about.zones.size(); k++) { told.roomLow[k] = four(about.zones[k].box.low); told.roomHigh[k] = four(about.zones[k].box.high); told.roomEye[k] = four(about.zones[k].eye, zones[k].usual); }
  told.roomVoid = voidsOf(about);
  told.rained[0] = dripped; told.sunNear = nearBox;
  for (std::size_t k = 0; k < KINDS && k + 1 + static_cast<std::size_t>(about.suns) < CHANNELS; k++) told.shining[k] = four(light_.bulbs[k + 1 + static_cast<std::size_t>(about.suns)]);
  return told;
}

/** How bright and of which colour every lamp that is on is now. */
int Look::tellBulbs(Picture& picture, const Mat4& view, bool beams) const {
  const LightNow& light_ = daylight.now();
  Bulbs told{};
  std::size_t many = 0;
  std::array<int, BULBS> slots{};
  int used = light_.sunOn ? 1 : 0;
  // Beams are lamps too. How they are spread is in what is worked out as their shadow: see beamHere in shadows.frag.
  if (beams && movers) for (std::size_t k = 0; k < std::min(movers->beams.size(), Movers::BEAMS); k++, many++) {
    const Movers::Beam& one = movers->beams[k];
    constexpr float ALL = 1;                      // it is in the shadow how much goes which way
    slots[many] = used++;
    told.at[many] = four(one.at, 0.004f); told.light[many] = four(one.light); told.axis[many] = {0, 0, 0, 0.004f};
    told.low[many] = {ALL, ALL, ALL, static_cast<float>(62 + k) + 64 * static_cast<float>(slots[many] + 1)}; told.high[many] = {ALL, ALL, ALL, 0};
    told.sees[k] = beamView[k]; told.way[many] = four(one.way, one.focus); told.edge[many] = {one.edge, one.full, one.near, one.reach};
    const Vec3 far_{14, 14, 14};
    told.from[many] = four(one.at - far_); told.to[many] = four(one.at + far_);
  }
  // A slot for a shadow: any that no lamp has that reaches the same places. The sun has the first.
  const auto free = [&](std::size_t which) {
    unsigned taken = light_.sunOn ? 1 : 0;
    const auto apart = [&](std::size_t i, std::size_t way_) { return told.from[i][way_] > told.to[which][way_] + 0.1f || told.from[which][way_] > told.to[i][way_] + 0.1f; };       // a little more: see shadows.frag
    for (std::size_t i = 0; i < which; i++) if (slots[i] >= 0 && !apart(i, 0) && !apart(i, 1) && !apart(i, 2)) taken |= 1u << slots[i];
    int slot = 0;
    while (slot < SLOTS && taken >> slot & 1) slot++;
    return slot < SLOTS ? slot : -1;
  };
  for (std::size_t k = 0; k < about.lamps.size(); k++) {
    const Lamp& one = about.lamps[k];
    const Vec3 much = light_.bulbs[static_cast<std::size_t>(1 + about.suns + one.group)], more{0.12f, 0.12f, 0.12f};
    if (much.x + much.y + much.z <= 0 || !bulbStates[k].drawn || many == BULBS) continue;
    if (!within({one.reach.low - more, one.reach.high + more}, view)) continue;
    const float half = length(one.axis);
    told.at[many] = four(one.at, one.thick + 0.35f * half); told.light[many] = four(one.colour * much, 0.35f * half * half);
    told.axis[many] = four(one.axis, one.thick);
    told.low[many] = four(one.low, static_cast<float>(k)); told.high[many] = four(one.high);
    told.from[many] = four(one.reach.low - more); told.to[many] = four(one.reach.high + more);
    slots[many] = free(many);                     // without one its shadow is worked out while colouring
    used = std::max(used, slots[many] + 1);
    told.low[many][3] += 64 * static_cast<float>(slots[many] + 1);
    many++;
  }
  for (std::size_t k = 0; k < FIRES && many < BULBS; k++) {
    const Fire& one = fires[k];
    if (one.one < 0) continue;
    const Vec3 far_{one.reach, one.reach, one.reach};
    told.back[k] = four(one.back);
    if (one.zone >= 0) { const Box& box = about.zones[static_cast<std::size_t>(one.zone)].box; told.backLow[k] = four(box.low); told.backHigh[k] = four(box.high); }
    if (!within({one.at - far_, one.at + far_}, view)) continue;
    told.at[many] = four(one.at, one.wide); told.light[many] = four(one.light, 0.5f * one.wide * one.wide); told.axis[many] = {0, 0, 0, one.wide};
    told.low[many] = {1, 1, 1, static_cast<float>(about.lamps.size() + k)}; told.high[many] = {1, 1, 1, 0};
    told.from[many] = four(one.at - far_); told.to[many] = four(one.at + far_);
    slots[many] = free(many);
    used = std::max(used, slots[many] + 1);
    told.low[many][3] += 64 * static_cast<float>(slots[many] + 1);
    many++;
  }
  if (beams && movers) for (std::size_t k = 0; k < std::min(movers->spots.size(), Movers::SPOTS) && many < BULBS; k++) {
    const Movers::Beam& one = movers->spots[k];
    const Vec3 far_{one.reach, one.reach, one.reach};
    told.from[many] = four(one.at - far_); told.to[many] = four(one.at + far_);
    if (!within({one.at - far_, one.at + far_}, view)) continue;
    if ((slots[many] = free(many)) < 0) { slots[many] = 0; continue; }       // no room for it
    told.at[many] = four(one.at, 0.004f); told.light[many] = four(one.light); told.axis[many] = {0, 0, 0, 0.004f};
    told.low[many] = {1, 1, 1, static_cast<float>(SPOT + static_cast<int>(k)) + 64 * static_cast<float>(slots[many] + 1)}; told.high[many] = {1, 1, 1, 0};
    told.way[many] = four(one.way, one.focus); told.edge[many] = {one.edge, one.full, one.near, one.reach};
    used = std::max(used, slots[many] + 1); many++;
  }
  if (pane) { told.pane = four(pane->way, pane->off); told.paneShare = paneShare; told.low_ = four(pane->box.low, pane->bend ? std::cos(pane->bend + 0.03f) : 0.999f); told.high_ = four(pane->box.high, pane->bend ? 0.08f : 0.03f); told.mirrors = paneSees;
    told.curve = pane->bend ? pane->curve : std::array<std::array<float, 4>, 3>{{{0, 0, 0, pane->way.x}, {0, 0, 0, pane->way.y}, {0, 0, 0, pane->way.z}}}; }
  told.many = static_cast<std::int32_t>(many); told.least = 0.025f * light_.usualLight; told.spare = light_.beamOut;
  picture.forColours(1, &told, sizeof told);
  return std::find(slots.begin(), slots.begin() + static_cast<std::ptrdiff_t>(many), -1) == slots.begin() + static_cast<std::ptrdiff_t>(many) ? used : SLOTS + 1;
}

void Look::begin(Picture& picture, const Scene& told, bool grass, bool plain) const {
  const std::array corners{Read{soft, Reads::Exact}, Read{noise, Reads::Repeated}, Read{lawn.where(), Reads::Once}, Read{lawn.whose(), Reads::Exact}, room.picture(grass ? about.materials[static_cast<std::size_t>(lawn.material())].picture : -1, Reads::Repeated)};
  picture.cornerTextures(0, std::span(corners).first(grass ? 5 : 1));
  const std::array colours{Read{noise, Reads::Repeated}, Read{evened, Reads::Once}, Read{ground, Reads::Once}, Read{rooms, Reads::Once}, Read{sun, Reads::Exact}, Read{bulbs, Reads::Exact}};
  picture.colourTextures(0, colours);
  const std::array more{Read{shade, Reads::Once}, Read{sunNear, Reads::Exact}};
  picture.colourTextures(10, more);
  const std::array before{Read{early, Reads::Exact}, Read{known, Reads::Exact}};
  const std::array glassy{Read{mirrored, Reads::Once}, Read{beamEach[0], Reads::Exact}, Read{beamEach[1], Reads::Exact}};
  if (plain) picture.colourTextures(12, before); else picture.colourTextures(12, glassy);
  picture.forCorners(0, &told, sizeof told);
  if (!grass) tellSways(picture);
  picture.forColours(0, &told, sizeof told);
  tellBulbs(picture, told.view, told.aoOn > 0.5f);
}

/** What is around the plot, and the sky. */
void Look::world(Picture& picture, const Lens& lens, float squeeze, float much) const {
  if (about.around < 0) return;
  const LightNow& light_ = daylight.now();
  const bool bright = [&] { for (const char* one : {"abandoned_tank_farm_03", "construction_yard", "suburban_garden", "wide_street_01"}) if (about.aroundName.find(one) != std::string::npos) return true; return false; }();       // the photos of a sunny day
  const struct { Lens lens; Vec3 tint; float cover; Vec3 sunAt; float gloom; Vec3 middle; float opened; float moment, heading, dome, ground; float squeeze, spare[3]; }
    told{lens, light_.tint * much, light_.air.cover, light_.sunWay, light_.air.dark, about.middle, bright ? 0.0f : 1.0f, now, about.heading, about.dome, about.below, squeeze, {}};
  picture.use(outside);
  const std::array textures{Read{noise, Reads::Repeated}, room.picture(about.around, Reads::Round), room.picture(about.skyMask, Reads::Round)};
  picture.colourTextures(0, textures);
  picture.forColours(0, &told, sizeof told);
  picture.draw(4);
}

/** What shiny things reflect: each room seen from its middle. A side of the cube at a time, so no frame takes long; the
 *  room one is in goes first, then the yard. Each twice at first, so mirrors show shine too. */
void Look::reflect(Frame& frame) {
  const int last_ = static_cast<int>(zones.size()) - 1;
  if (reflecting < 0) {
    int best = -1, least = 1000;
    for (int k = 0; k <= last_; k++) {
      const Zone& one = zones[static_cast<std::size_t>(k)];
      if (!one.stale) continue;
      const int order = (k == daylight.within() ? 0 : k == last_ ? 1 : 2) + one.times * 3;
      if (order < least) { least = order; best = k; }
    }
    if (best < 0) return;
    reflecting = best; step = 0;
    zones[static_cast<std::size_t>(best)].stale = false;
  }
  Zone& zone = zones[static_cast<std::size_t>(reflecting)];
  const bool yard = reflecting >= about.areas;
  const float usual = yard ? daylight.now().usualOut : daylight.now().usualLight;
  if (step > 0 && step < 6 && std::abs(usual - usualThen) > 0.15f * std::max(usual, usualThen)) {          // a lamp went on or off halfway: anew, or its sides differ
    zone.stale = true;
    reflecting = -1;
    return;
  }
  if (step < 6) {
    const Eye eye = eyeOf(about.zones[static_cast<std::size_t>(reflecting)].eye, static_cast<std::size_t>(step));
    const Sight sight{viewOf(eye), eye.at, 2.0f / static_cast<float>(detail.reflection)};
    Scene told = scene(sight);
    told.upward = 1; told.squeeze = 0; told.aoOn = 0; told.roomOnly = reflecting;
    const float outer_ = daylight.now().outer, much = yard ? 1 : 1 / outer_;       // seen from a room the world outside is no brighter than it is lit
    told.skyOut = told.skyOut * much; told.outPart *= much; told.usualOut *= much;
    if (yard) told.lampOut = 0;                   // one picture for all sides of a building: a lamp on one side is not to shine in metal on the other
    if (step == 0) usualThen = usual;
    frame.draw({.colour = rawPainted, .depth = rawDepth, .resolved = rawFlat, .clear = {{0, 0, 0, 1}}, .clearDepth = true}, [&](Picture& picture) {
      picture.use(solidBlind);
      picture.forCorners(0, &sight.view, sizeof sight.view);
      tellSways(picture);
      room.shapes(picture, sight, Room::Of::Solid);
      room.surfaces(picture, sight, programs, [&] { begin(picture, told); });
      world(picture, lensOf(eye), 0, much);
    });
    frame.copy(rawFlat, raw, step);
    if (++step == 6) frame.smaller(raw);
    return;
  }
  const float most = yard ? 30 + (1.2f - 30) * std::clamp(daylight.now().lampOut, 0.0f, 1.0f) : 30;
  // The same picture, more blurred in every smaller copy.
  for (int level = step == 6 ? 0 : 1; level <= (step == 6 ? 0 : LEVELS); level++) for (std::size_t side = 0; side < 6; side++) {
    const struct { std::array<float, 4> ahead, right, down; float rough, wide, most, spare; } told{four(SIDES[side].ahead), four(SIDES[side].right), four(SIDES[side].down),
      std::max(static_cast<float>(level) / LEVELS, 0.03f), static_cast<float>(detail.reflection), most * usualThen, 0};
    const int size = detail.reflection >> level;
    frame.draw({.colour = rooms, .layer = reflecting * 6 + static_cast<int>(side), .level = level, .clear = {{0, 0, 0, 1}}, .area = {0, 0, size, size}}, [&](Picture& picture) {
      picture.use(roughen);
      const Read from{raw, Reads::Once};
      picture.colourTextures(0, {&from, 1});
      picture.forColours(0, &told, sizeof told);
      picture.draw(4);
    });
  }
  if (++step < 8) return;
  zone.usual = usualThen;
  if (++zone.times == 1) zone.stale = true;       // once more, now that it can reflect itself
  reflecting = -1;
}

/** Drizzle comes down slowly, large drops fast, m/s. */
static float fallSpeed(float rain) { return 2.5f + 6 * std::sqrt(rain); }
/** How much rain slants, m aside per m down: wind that slowly turns, dies down and picks up, with gusts. Drizzle is blown about most easily. */
static std::array<float, 2> slant(float t, float rain) {
  const float wind = std::max(1.5f + 1.2f * std::sin(t * 0.13f) + 0.9f * std::sin(t * 0.047f + 2) + 0.6f * std::sin(t * 0.7f) * std::sin(t * 0.21f + 1), 0.0f) * (0.7f + 1.2f * rain);
  const float turn = 0.6f + 0.9f * std::sin(t * 0.023f), much = wind / fallSpeed(rain);
  return {std::cos(turn) * much, std::sin(turn) * much};
}
/** What the flat glass that is largest in the picture mirrors: all of it seen again by an eye as far behind the glass, only as far as
 *  the glass goes. Other glass has to do with the pictures of reflect(). */
void Look::mirror(Frame& frame, const Eye& eye, float seconds) {
  if (!detail.panes) return;
  const Mat4 view = viewOf(eye);
  constexpr float REACH = 7, LEAST = 0.004f;      // metres; the part of the picture it has to fill
  const auto cropOf = [&](const Room::Pane& one) -> std::optional<std::array<float, 4>> {
    if (!within(one.box, view)) return {};
    std::array<float, 4> all{9, 9, -9, -9};
    for (int k = 0; k < 8; k++) {
      const float x = k & 1 ? one.box.high.x : one.box.low.x, y = k & 2 ? one.box.high.y : one.box.low.y, z = k & 4 ? one.box.high.z : one.box.low.z;
      const auto row = [&](std::size_t n) { return view.m[n] * x + view.m[4 + n] * y + view.m[8 + n] * z + view.m[12 + n]; };
      if (row(3) < 0.01f) { all = {-1, -1, 1, 1}; break; }           // partly next to the eye
      all = {std::min(all[0], row(0) / row(3)), std::min(all[1], row(1) / row(3)), std::max(all[2], row(0) / row(3)), std::max(all[3], row(1) / row(3))};
    }
    all = {std::max(all[0] - 0.01f, -1.0f), std::max(all[1] - 0.01f, -1.0f), std::min(all[2] + 0.01f, 1.0f), std::min(all[3] + 0.01f, 1.0f)};
    if (all[0] >= all[2] || all[1] >= all[3]) return {};
    return std::array{(all[0] + all[2]) / 2, (all[1] + all[3]) / 2, (all[2] - all[0]) / 2, (all[3] - all[1]) / 2};
  };
  const int here = daylight.zoneAt(eye.at);
  const auto worth = [&](const Room::Pane& one) {
    if (one.area < 0.04f) return 0.0f;
    const float side = dot(one.way, eye.at) - one.off;
    const Vec3 near{std::clamp(eye.at.x, one.box.low.x, one.box.high.x), std::clamp(eye.at.y, one.box.low.y, one.box.high.y), std::clamp(eye.at.z, one.box.low.z, one.box.high.z)};
    const float away = length(near - eye.at);
    if (std::abs(side) < 0.01f || away > REACH) return 0.0f;
    const auto crop = cropOf(one);
    if (!crop || (*crop)[2] * (*crop)[3] < LEAST) return 0.0f;
    const int there = daylight.zoneAt((one.box.low + one.box.high) * 0.5f + one.way * (side < 0 ? -0.4f : 0.4f));
    return (*crop)[2] * (*crop)[3] * std::min((REACH - away) * 0.5f, 1.0f) * (here >= 0 && there >= 0 && here != there ? 0.1f : 1.0f);         // most likely there is a wall before it
  };
  const Room::Pane* best = nullptr; float most = 0;
  for (const Room::Pane& one : room.panes()) if (const float much = worth(one); much > most) { most = much; best = &one; }
  const auto same = [&](const Room::Pane& one) { return pane && one.off == pane->off && dot(one.way, pane->way) > 0.99999f && meet(one.box, pane->box); };
  if (pane) for (const Room::Pane& one : room.panes()) if (same(one)) { pane = one; break; }        // more of it may have come in
  const float mine = pane ? worth(*pane) : 0;
  if (mine <= 0) { pane.reset(); paneShare = 0; }
  const bool leaving = pane && best && !same(*best) && most > 1.5f * mine;
  if (leaving && paneShare <= 0) pane.reset();
  if (!pane && best) pane = *best;
  const float wanted = !pane || (leaving && !same(*best)) ? 0.0f : 1.0f, step_ = seconds / 0.25f;
  paneShare += std::clamp(wanted - paneShare, -step_, step_);
  paneFading = pane && (paneShare != wanted || wanted == 0);
  if (!pane) return;
  paneCrop = *cropOf(*pane);
  if (pane->bend) {                               // its parts mirror what is a little beside that
    const float beside = std::min(2 * pane->bend, 0.35f);
    paneCrop[2] += beside / length(eye.right); paneCrop[3] += beside / length(eye.up);
  }

  // The eye behind the glass, and of what it sees only what is in the pane.
  const float side = dot(pane->way, eye.at) - pane->off;
  const Vec3 way = side < 0 ? pane->way * -1 : pane->way; const float off = side < 0 ? -pane->off : pane->off;
  const auto turned = [&](Vec3 one) { return one - way * (2 * dot(way, one)); };
  Eye behind{turned(eye.at) + way * (2 * off), turned(eye.ahead), turned(eye.right), turned(eye.up), eye.near};
  Mat4 seen = viewOf(behind);
  const auto [x, y, wide_, high_] = paneCrop;
  for (std::size_t c = 0; c < 4; c++) { float* m = &seen.m[c * 4]; m[0] = (m[0] - x * m[3]) / wide_; m[1] = (m[1] - y * m[3]) / high_; }
  behind.ahead = behind.ahead + behind.right * x + behind.up * y; behind.right = behind.right * wide_; behind.up = behind.up * high_;
  // Nothing behind the glass: it is 1 there, as usual at the least distance, and still runs to nearly 0 far away.
  float steep = 1e-3f;
  for (const float a : {-1.0f, 1.0f}) for (const float b : {-1.0f, 1.0f}) steep = std::max(steep, dot(way, behind.ahead + behind.right * a + behind.up * b));
  const float part = 0.999f / steep; const std::array<float, 4> plane{way.x, way.y, way.z, -off};
  for (std::size_t c = 0; c < 4; c++) seen.m[c * 4 + 2] = seen.m[c * 4 + 3] - part * plane[c];

  paneSees = seen;
  const Sight sight{seen, behind.at, 4 * length(behind.up) / static_cast<float>(std::max(high / 2, 1))};
  Scene told = scene(sight);
  told.upward = 1; told.squeeze = 0; told.aoOn = 0;
  frame.draw({.colour = mirrorPainted, .depth = mirrorDepth, .resolved = mirrored, .clear = {{0, 0, 0, 1}}, .clearDepth = true}, [&](Picture& picture) {
    picture.use(solidBlind);
    picture.forCorners(0, &sight.view, sizeof sight.view);
    tellSways(picture);
    room.shapes(picture, sight, Room::Of::Solid);
    if (movers && !movers->all.empty()) {
      picture.use(movedBlind);
      picture.forCorners(0, &sight.view, sizeof sight.view);
      movers->shapes(picture, sight.view);
    }
    room.surfaces(picture, sight, programs, [&] { begin(picture, told); });
    moving(picture, told, false);
    world(picture, lensOf(behind), 0);
  });
}

/** Fog and rain, over the picture that is there. */
void Look::mist(Frame& frame, const Lens& lens) {
  const LightNow& light_ = daylight.now();
  const Air& air = light_.air;
  if (air.fog + air.banks + air.rain < 1e-4f) return;
  struct { Lens lens; Vec3 shine; float fog; Vec3 glare; float high; Vec3 sunWay; float banks; float rain, moment, exposure; std::int32_t roomMany;
    std::array<std::array<float, 4>, ZONES> low, top; std::array<std::array<float, 4>, StoredRoom::VOIDS> voids; std::array<std::array<float, 4>, MIST_LAMPS> spot, shines; std::array<float, 4> groundBox; std::int32_t lampMany; float fallen; std::array<float, 2> lean; } told{};
  told.groundBox = groundBox(); told.voids = voidsOf(about);
  const float dark = 1 - 0.6f * air.dark, grey = lum(light_.tint) * 0.6f;
  told.lens = lens; told.shine = (light_.tint * (0.35f * 0.6f) + Vec3{1, 1, 1} * (0.65f * grey)) * dark; told.fog = air.fog;
  told.glare = light_.sunOn ? light_.sunColour * (light_.outer * 0.05f) : Vec3{}; told.high = air.high; told.sunWay = light_.sunWay; told.banks = air.banks;
  told.rain = air.rain; told.fallen = fallen; told.lean = slant(now, air.rain); told.moment = now; told.exposure = light_.exposure; told.roomMany = static_cast<std::int32_t>(about.zones.size());
  for (std::size_t k = 0; k < about.zones.size(); k++) { told.low[k] = four(about.zones[k].box.low); told.top[k] = four(about.zones[k].box.high); }
  std::size_t many = 0;
  for (const Lamp& one : about.lamps) {           // only those outside
    const Vec3 much = light_.bulbs[static_cast<std::size_t>(1 + about.suns + one.group)];
    if (many >= MIST_LAMPS || much.x + much.y + much.z <= 0 || daylight.zoneAt(one.at) != static_cast<int>(about.zones.size()) - 1) continue;
    told.spot[many] = four(one.at);
    told.shines[many++] = four(one.colour * much * ((one.low.x + one.low.y + one.low.z + one.high.x + one.high.y + one.high.z) / 6 * light_.lampOut));
  }
  told.lampMany = static_cast<std::int32_t>(many);
  frame.draw({.colour = fogged, .clear = {{0, 0, 0, 1}}}, [&](Picture& picture) {
    picture.use(misty);
    const std::array textures{Read{noise, Reads::Repeated}, Read{open, Reads::Once}, Read{early, Reads::Exact}, Read{ground, Reads::Once}};
    picture.colourTextures(0, textures);
    picture.forColours(0, &told, sizeof told);
    picture.draw(4);
  });
  std::swap(open, fogged);
}

Texture Look::draw(Frame& frame, const Camera& camera, float moment, const Room::News& news) {
  return draw(frame, camera.eye(static_cast<float>(std::max(window.width(), 2)) / static_cast<float>(std::max(window.height(), 2))), moment, news);
}

Texture Look::draw(Frame& frame, const Eye& eye, float moment, const Room::News& news, const After& instead) {
  fit();
  const float before = now;
  now = std::fmod(moment, 3600.0f);
  fallen = std::fmod(fallen + std::clamp(now - before, 0.0f, 0.1f) * fallSpeed(daylight.now().air.rain), 2000.0f);
  take(news);
  fade(std::clamp(now - before, 0.0f, 0.1f));
  mixLight(frame);
  if (daylight.now().air.rain > 0.001f) dripped = std::fmod(dripped + std::clamp(now - before, 0.0f, 0.1f) * (0.35f + 1.3f * daylight.now().air.rain), 4000.0f);
  sunShadow(frame);
  sunClose(frame, eye.at + unit(eye.ahead) * (NEAR_SUN * 0.25f));
  movedShadow(frame);
  beamShadow(frame);
  if (movers) movers->moved = false;
  lampShadow(frame, eye.at);
  burn(frame, std::clamp(now - before, 0.0f, 0.1f));
  reflect(frame);
  mirror(frame, eye, std::clamp(now - before, 0.0f, 0.1f));

  const Lens lens = lensOf(eye);
  const Sight sight{viewOf(eye), eye.at, 2 * length(eye.up) / static_cast<float>(high), true, true};
  const float exposure = daylight.now().exposure, screen[2] = {static_cast<float>(wide), static_cast<float>(high)};
  const auto over = [&](Program program, Texture into, std::span<const Read> textures, const void* told, std::size_t size) {
    frame.draw({.colour = into, .clear = {{0, 0, 0, 1}}}, [&](Picture& picture) {
      picture.use(program);
      picture.colourTextures(0, textures);
      picture.forColours(0, told, size);
      picture.draw(4);
    });
  };

  // How far everything is, and from that the dark corners.
  frame.draw({.colour = facing, .depth = early, .clear = {{0, 0, 0, 0}}, .clearDepth = true, .keepDepth = true}, [&](Picture& picture) {
    picture.use(solidEarly);
    picture.forCorners(0, &sight.view, sizeof sight.view);
    tellSways(picture);
    const auto from = four(eye.at);
    picture.forColours(0, &from, sizeof from);
    room.shapes(picture, sight, Room::Of::Solid);
    if (movers && !movers->all.empty()) {
      picture.use(movedEarly);
      picture.forCorners(0, &sight.view, sizeof sight.view);
      picture.forColours(0, &from, sizeof from);
      movers->shapes(picture, sight.view);
    }
  });
  const struct { Lens lens; float screen[2], spare[2]; } here{lens, {screen[0], screen[1]}, {}};
  const std::array depthOnly{Read{early, Reads::Exact}};
  const std::array both{Read{creased, Reads::Once}, Read{early, Reads::Exact}};
  Moved moved_{};
  if (movers) {
    for (std::size_t k = 0; k < std::min(movers->beams.size(), Movers::BEAMS); k++) {
      const Movers::Beam& one = movers->beams[k];
      moved_.view[k] = beamView[k]; moved_.at[k] = four(one.at, one.near); moved_.way[k] = four(one.way, one.focus); moved_.edge[k] = {one.edge, one.full, 0, 0};
    }
    Vec3 low{1e9f, 1e9f, 1e9f}, top{-1e9f, -1e9f, -1e9f};
    for (std::size_t k = 0; k < std::min(movers->spots.size(), Movers::SPOTS); k++) {
      const Movers::Beam& one = movers->spots[k];
      moved_.spotAt[k] = four(one.at, one.near); moved_.spotWay[k] = four(one.way, one.focus); moved_.spotEdge[k] = {one.edge, one.full, one.reach, 0};
    }
    for (const Movers::Ball& one : movers->dark) if (moved_.many < static_cast<std::int32_t>(Movers::DARK)) {
      moved_.dark[static_cast<std::size_t>(moved_.many++)] = four(one.at, one.radius);
      low = {std::min(low.x, one.at.x - one.radius), std::min(low.y, one.at.y - one.radius), std::min(low.z, one.at.z - one.radius)}; top = {std::max(top.x, one.at.x + one.radius), std::max(top.y, one.at.y + one.radius), std::max(top.z, one.at.z + one.radius)};
    }
    if (moved_.many) moved_.all = four((low + top) * 0.5f, length(top - low) * 0.5f);
  }
  frame.draw({.colour = creased}, [&](Picture& picture) {
    picture.use(creases);
    picture.colourTextures(0, depthOnly);
    picture.forColours(0, &here, sizeof here);
    picture.forColours(1, &moved_.all, offsetof(Moved, spare) - offsetof(Moved, all) + sizeof moved_.spare);
    picture.draw(4);
  });
  over(even, evened, both, &here, sizeof here);

  const Scene told = scene(sight);
  int sheets_ = 0; bool every = true;             // every: every shadow has its place there
  for (const bool rough : {true, false}) {
    const Texture into = rough ? knownRough : knownRaw;
    frame.draw({.colour = into, .layers = SHEETS, .clear = {{1, 1, 1, 1}}}, [&](Picture& picture) {
      const struct { Lens lens; std::int32_t rough, sheets, spare[2]; } much{lens, rough, sheets_, {}};
      picture.use(shadows);
      const std::array textures{Read{early, Reads::Exact}, Read{facing, Reads::Exact}, Read{sun, Reads::Exact}, Read{sunNear, Reads::Exact}, Read{bulbs, Reads::Exact}, Read{rough ? known : knownEven, Reads::Exact}, Read{rough ? known : knownRough, Reads::Exact}, Read{beamEach[0], Reads::Exact}, Read{beamEach[1], Reads::Exact}};
      picture.colourTextures(0, textures);
      picture.forColours(0, &told, sizeof told);
      const int used = tellBulbs(picture, told.view, true);
      picture.forColours(3, &moved_, sizeof moved_);
      every = used <= SLOTS; sheets_ = std::min((used + 3) / 4, SHEETS);
      picture.forColours(2, &much, sizeof much);
      picture.draw(4);
    });
    frame.draw({.colour = rough ? knownEven : known, .layers = SHEETS, .clear = {{1, 1, 1, 1}}}, [&](Picture& picture) {
      const struct { Lens lens; float screen[2], rough; std::int32_t sheets; } much{lens, {screen[0], screen[1]}, rough ? 1.0f : 0.0f, sheets_};
      picture.use(calm);
      const std::array textures{Read{into, Reads::Exact}, Read{early, Reads::Exact}, Read{facing, Reads::Exact}};
      picture.colourTextures(0, textures);
      picture.forColours(0, &much, sizeof much);
      picture.draw(4);
    });
  }
  frame.draw({.colour = painted, .depth = paintedDepth, .resolved = resolved, .clear = {{0, 0, 0, 1}}, .clearDepth = true}, [&](Picture& picture) {
    picture.use(solidBlind);                      // depth first, so nothing hidden is coloured
    picture.forCorners(0, &sight.view, sizeof sight.view);
    tellSways(picture);
    room.shapes(picture, sight, Room::Of::Solid);
    if (movers && !movers->all.empty()) {
      picture.use(movedBlind);
      picture.forCorners(0, &sight.view, sizeof sight.view);
      movers->shapes(picture, sight.view);
    }
    room.surfaces(picture, sight, every ? lean : programs, [&] { begin(picture, told); });
    moving(picture, told, false);
    if (lawn.grows()) {
      picture.use((every ? lean : programs)[static_cast<std::size_t>(Surface::Lawn)]);
      begin(picture, told, true);
      room.material(picture, lawn.material());
      lawn.draw(picture, sight);
    }
    world(picture, lens, exposure);
  });
  const std::array flat{Read{resolved, Reads::Once}};
  over(plainly, open, flat, &exposure, sizeof exposure);
  frame.draw({.colour = open, .depth = early, .keepDepth = true}, [&](Picture& picture) {
    room.glass(picture, sight, programs, [&] { begin(picture, told, false, false); });
    moving(picture, told, true);
    marks(picture, sight.view);
    points(picture, sight.view, eye, exposure);
  });
  if (shows) shows->draw(frame, eye, open, early, fogged, daylight.now().usualLight);
  mist(frame, lens);
  if (instead) return instead(frame, open, exposure);

  Texture from = open;
  float size[2] = {screen[0], screen[1]};
  for (std::size_t k = 0; k < glows.size(); k++) {
    const struct { float screen[2], first, spare; } much{{size[0], size[1]}, k ? 0 : 1.2f / exposure, 0};
    const std::array one{Read{from, Reads::Once}};
    over(shrink, glows[k], one, &much, sizeof much);
    from = glows[k];
    for (std::size_t i = 0; i < 2; i++) size[i] = std::max(std::floor(screen[i] / static_cast<float>(2 << k)), 1.0f);
  }
  const std::array all{Read{open, Reads::Once}, Read{glows[1], Reads::Once}, Read{glows[2], Reads::Once}, Read{glows[4], Reads::Once}};
  const std::array done{Read{shown, Reads::Once}};
  over(finish, shown, all, &exposure, sizeof exposure);
  over(smooth, last, done, screen, sizeof screen);
  if (fullWide == wide && fullHigh == high) return last;
  const std::array drawn{Read{last, Reads::Once}};
  over(larger, whole, drawn, screen, sizeof screen);
  return whole;
}

bool Look::settled() const {
  const LightNow& light_ = daylight.now();
  if (light_.turning || (light_.sunOn && sunStale) || reflecting >= 0 || paneFading || fading.part < 1) return false;
  for (std::size_t k = 0; k < bulbStates.size(); k++) if (bulbStates[k].stale && lum(light_.bulbs[static_cast<std::size_t>(1 + about.suns + about.lamps[k].group)]) > 0) return false;
  return std::none_of(zones.begin(), zones.end(), [](const Zone& one) { return one.stale; });
}

}  // namespace engine
