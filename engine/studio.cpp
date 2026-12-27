#include "engine/studio.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "engine/noise.h"

namespace engine {

namespace {

constexpr std::uint32_t PIECE_AT[] = {
#include "shaders/piece.vert.inc"
};
constexpr std::uint32_t PIECE[] = {
#include "shaders/piece.frag.inc"
};
constexpr std::uint32_t BACKDROP[] = {
#include "shaders/backdrop.frag.inc"
};
constexpr std::uint32_t FULL[] = {
#include "shaders/full.vert.inc"
};
constexpr std::uint32_t NOTHING[] = {
#include "shaders/solid.frag.inc"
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
constexpr std::uint32_t SHRINK[] = {
#include "shaders/shrink.frag.inc"
};
constexpr std::uint32_t FINISH[] = {
#include "shaders/finish.frag.inc"
};
constexpr std::uint32_t SMOOTH[] = {
#include "shaders/smooth.frag.inc"
};

constexpr int SAMPLES = 4, SHADOW = 2048;
constexpr float EXPOSURE = 1.0f, CREASE = 0.22f;  // CREASE: of the usual 14 cm, for something small seen from near

/** From the middle of the thing: where it stands, m; half its width, m; how much light it gives there. */
struct Lamp { Vec3 at; float wide; Vec3 light; };
constexpr std::array<Lamp, 4> SET{{{{2.6f, -3.4f, 2.1f}, 0.28f, {1.25f, 1.17f, 1.06f}}, {{-3.6f, -1.8f, 0.5f}, 0.45f, {0.26f, 0.31f, 0.38f}},
  {{-1.6f, 3.4f, 1.6f}, 0.25f, {1.15f, 1.20f, 1.26f}}, {{3.2f, 2.6f, 0.6f}, 0.35f, {0.32f, 0.33f, 0.35f}}}};

std::array<float, 4> four(Vec3 v, float w = 0) { return {v.x, v.y, v.z, w}; }

struct Told { std::array<float, 4> eye; float screen[2], squeeze, spare; struct One { Mat4 view; std::array<float, 4> at, light, how; }; std::array<One, 4> lamps; };
struct Matter { std::array<float, 4> tone, edge, wears, lit, rows; };

}  // namespace

Studio::Studio(Window& window_) : window(window_) {
  using Corners = Drawn::Corners; using Hidden = Drawn::Hidden; using Over = Drawn::Over;
  const auto passOver = [&](std::span<const std::uint32_t> code, Dots dots, int textures, int values = 1) { return window.program(FULL, code, {.dots = dots, .colourTextures = textures, .cornerValues = 0, .colourValues = values}); };
  near = window.program(PIECE_AT, NOTHING, {.corners = Corners::Mesh, .hidden = Hidden::Drawn, .colour = false, .depth = true, .colourValues = 0});
  blind = window.program(PIECE_AT, NOTHING, {.corners = Corners::Mesh, .hidden = Hidden::Drawn, .depth = true, .blind = true, .samples = SAMPLES, .colourValues = 0});
  piece = window.program(PIECE_AT, PIECE, {.corners = Corners::Mesh, .hidden = Hidden::Kept, .depth = true, .samples = SAMPLES, .colourTextures = 7, .colourValues = 2});
  glass = window.program(PIECE_AT, PIECE, {.corners = Corners::Mesh, .over = Over::Cover, .hidden = Hidden::Kept, .depth = true, .samples = SAMPLES, .colourTextures = 7, .colourValues = 2});
  backdrop = window.program(FULL, BACKDROP, {.depth = true, .samples = SAMPLES, .cornerValues = 0});
  creases = passOver(CREASES, Dots::One, 1, 2); even = passOver(EVEN, Dots::One, 2); plainly = passOver(PLAINLY, Dots::Light, 1);
  shrink = passOver(SHRINK, Dots::Light, 1); finish = passOver(FINISH, Dots::Window, 4); smooth = passOver(SMOOTH, Dots::Window, 1);
  noise = makeNoise(window);
  constexpr std::array<std::uint8_t, 4> BLACK{0, 0, 0, 255};
  nothing = window.texture({.dots = Dots::Plain});
  window.fill(nothing, BLACK.data(), BLACK.size());
  for (Texture& one : dark) one = window.texture({.width = SHADOW, .height = SHADOW, .dots = Dots::Depth, .drawn = true});
}

void Studio::fit() {
  const int w = std::max(window.width(), 2), h = std::max(window.height(), 2);
  if (w == wide && h == high) return;
  drop();
  wide = w; high = h;
  const auto sheet = [&](Dots dots, int part = 1, int samples = 1) { return window.texture({.width = std::max(w / part, 1), .height = std::max(h / part, 1), .dots = dots, .drawn = true, .samples = samples}); };
  painted = sheet(Dots::Light, 1, SAMPLES); paintedDepth = sheet(Dots::Depth, 1, SAMPLES); resolved = sheet(Dots::Light); early = sheet(Dots::Depth);
  creased = sheet(Dots::One, 2); evened = sheet(Dots::One); open = sheet(Dots::Light); shown = sheet(Dots::Window); last = sheet(Dots::Window);
  for (std::size_t k = 0; k < glows.size(); k++) glows[k] = sheet(Dots::Light, 2 << k);
}

void Studio::drop() {
  if (!wide) return;
  for (const Texture one : {painted, paintedDepth, resolved, early, creased, evened, open, shown, last}) window.drop(one);
  for (const Texture one : glows) window.drop(one);
}

Studio::~Studio() {
  drop();
  for (const Texture one : dark) window.drop(one);
  window.drop(noise); window.drop(nothing);
}

/** What piece.vert is told. */
struct Placed { Mat4 view; Machine::Place place; };

/** All that can't be seen through, only as shapes. */
void Studio::shapes(Picture& picture, const Machine& machine, const Mat4& view) const {
  for (const auto& [path, section] : machine.sections()) {
    picture.use(section.mesh);
    for (const Machine::Group& one : section.groups) {
      if (one.hidden || section.matters[one.matter].kind == Machine::Kind::Glass) continue;
      const Placed place{view, machine.place(one.bone)};
      picture.forCorners(0, &place, sizeof place);
      picture.draw(one.first, one.many);
    }
  }
}

Texture Studio::draw(Frame& frame, const Machine& machine, const Eye& eye, double moment, bool moved, const std::map<std::string, float>& fresh) {
  fit();
  const float across = static_cast<float>(wide), down = static_cast<float>(high);
  const auto over = [&](Program program, Texture into, std::span<const Read> textures, const void* told, std::size_t size) {
    frame.draw({.colour = into, .clear = {{0, 0, 0, 1}}}, [&](Picture& picture) {
      picture.use(program);
      picture.colourTextures(0, textures);
      picture.forColours(0, told, size);
      picture.draw(4);
    });
  };

  // What each lamp sees: only anew if something moved.
  if (moved && !machine.sections().empty()) {
    const Box box = machine.around();
    const Vec3 middle = (box.low + box.high) * 0.5f; const float radius = length(box.high - box.low) * 0.5f;
    for (std::size_t k = 0; k < LAMPS; k++) {
      const Vec3 at = middle + SET[k].at * std::max(radius / 0.5f, 1.0f), ahead = unit(middle - at), right = unit(cross(ahead, {0, 0, 1}));
      const float half = radius * 1.04f / length(middle - at);
      lamps[k] = {at, ahead, right * half, cross(right, ahead) * half, std::max(length(middle - at) - radius * 1.1f, 0.2f)};
      frame.draw({.depth = dark[k], .clearDepth = true, .keepDepth = true}, [&](Picture& picture) { picture.use(near); shapes(picture, machine, viewOf(lamps[k])); });
    }
  }

  const Mat4 view = viewOf(eye);
  frame.draw({.depth = early, .clearDepth = true, .keepDepth = true}, [&](Picture& picture) { picture.use(near); shapes(picture, machine, view); });
  const struct { std::array<float, 4> at, ahead, right, up; float screen[2], part, spare; } here{four(eye.at, eye.near), four(eye.ahead), four(eye.right), four(eye.up), {across, down}, CREASE, 0};
  const struct { std::array<float, 4> all; std::array<std::array<float, 4>, 16> balls; std::int32_t many, spare[3]; } none{};
  frame.draw({.colour = creased}, [&](Picture& picture) {
    const std::array depth{Read{early, Reads::Exact}};
    picture.use(creases);
    picture.colourTextures(0, depth);
    picture.forColours(0, &here, sizeof here);
    picture.forColours(1, &none, sizeof none);
    picture.draw(4);
  });
  const std::array both{Read{creased, Reads::Once}, Read{early, Reads::Exact}};
  over(even, evened, both, &here, sizeof here);

  Told told{four(eye.at), {across, down}, EXPOSURE, 0, {}};
  for (std::size_t k = 0; k < LAMPS; k++) {
    told.lamps[k] = {viewOf(lamps[k]), four(lamps[k].at), four(SET[k].light), {SET[k].wide, 0.5f / std::max(length(lamps[k].right), 1e-6f), lamps[k].near, 0}};
  }
  const auto pieces = [&](Picture& picture, bool clear) {
    picture.use(clear ? glass : piece);
    picture.forColours(0, &told, sizeof told);
    for (const auto& [path, section] : machine.sections()) {
      const auto lit = fresh.find(path);
      picture.use(section.mesh);
      for (const Machine::Group& one : section.groups) {
        const Machine::Matter& made = section.matters[one.matter];
        if (one.hidden || (made.kind == Machine::Kind::Glass) != clear) continue;
        Matter matter{four(made.tone, static_cast<float>(made.kind)), four(made.edge, made.rough), {made.wear, made.seed, made.glow, (made.kind == Machine::Kind::Coat ? made.broad : made.brushed) ? 1.0f : 0.0f}, {}, {0, 0, 0, lit == fresh.end() ? 0 : lit->second}};
        Texture dots = nothing;
        for (const Machine::Screen& screen : section.screens) if (screen.matter == one.matter) {
          dots = screen.texture;
          matter.lit = {screen.at[0], screen.at[1], screen.size[0], screen.size[1]};
          matter.rows = {static_cast<float>(screen.wide), static_cast<float>(screen.high), static_cast<float>(static_cast<long>(moment * static_cast<double>(screen.rate)) % screen.frames), matter.rows[3]};
        }
        const std::array textures{Read{noise, Reads::Repeated}, Read{evened, Reads::Once}, Read{dots, Reads::Exact}, Read{dark[0], Reads::Exact}, Read{dark[1], Reads::Exact}, Read{dark[2], Reads::Exact}, Read{dark[3], Reads::Exact}};
        const Placed place{view, machine.place(one.bone)};
        picture.colourTextures(0, textures);
        picture.forCorners(0, &place, sizeof place);
        picture.forColours(1, &matter, sizeof matter);
        picture.draw(one.first, one.many);
      }
    }
  };
  frame.draw({.colour = painted, .depth = paintedDepth, .resolved = resolved, .clear = {{0, 0, 0, 1}}, .clearDepth = true}, [&](Picture& picture) {
    const float behind[2] = {across / down, EXPOSURE};
    picture.use(backdrop);
    picture.forColours(0, behind, sizeof behind);
    picture.draw(4);
    picture.use(blind);
    shapes(picture, machine, view);
    pieces(picture, false);
    pieces(picture, true);
  });

  const std::array flat{Read{resolved, Reads::Once}};
  over(plainly, open, flat, &EXPOSURE, sizeof EXPOSURE);
  Texture from = open;
  float size[2] = {across, down};
  for (std::size_t k = 0; k < glows.size(); k++) {
    const struct { float screen[2], first, spare; } much{{size[0], size[1]}, k ? 0 : 1.2f / EXPOSURE, 0};
    const std::array one{Read{from, Reads::Once}};
    over(shrink, glows[k], one, &much, sizeof much);
    from = glows[k];
    size[0] = std::max(std::floor(across / static_cast<float>(2 << k)), 1.0f); size[1] = std::max(std::floor(down / static_cast<float>(2 << k)), 1.0f);
  }
  const std::array all{Read{open, Reads::Once}, Read{glows[1], Reads::Once}, Read{glows[2], Reads::Once}, Read{glows[4], Reads::Once}};
  const std::array done{Read{shown, Reads::Once}};
  over(finish, shown, all, &EXPOSURE, sizeof EXPOSURE);
  over(smooth, last, done, here.screen, sizeof here.screen);
  return last;
}

}  // namespace engine
