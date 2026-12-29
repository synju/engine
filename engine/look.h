// The picture of a room: its materials, all its light and shadows, reflections, glass, grass, weather and final colours.
// What each technique is: techstack.md of drone-nn.
#pragma once

#include <optional>

#include "engine/daylight.h"
#include "engine/effects.h"
#include "engine/lawn.h"
#include "engine/movers.h"
#include "engine/room.h"

namespace engine {

/** How much is drawn. */
struct Detail {
  int samples = 4;                                // looks for each dot, for smooth edges: 1, 2, 4 or 8
  int sun = 8192;                                 // how many dots wide the sun sees the plot
  int sunNear = 4096;                             // and the few metres close by
  int lamp = 1536;                                // and a lamp each way
  int reflection = 512;                           // and how large what is reflected is
  bool panes = true;                              // whether the flat glass one is at mirrors all that is there now, drawn anew each time
  int dots = 1920 * 1200;                         // how many dots at most: a larger window gets its picture made larger
};

class Look {
public:
  Look(Window& window, Room& room, Daylight& daylight, const Detail& detail = {});
  /** The room from there. moment: seconds since the start, for what moves. Gives the finished picture, as large as the window. */
  Texture draw(Frame& frame, const Camera& camera, float moment, const Room::News& news);
  /** The same through another eye: how small half of what is seen one metre away is comes with it. instead: what makes the
   *  finished picture from the plain light, in place of what an eye would see. */
  using After = std::function<Texture(Frame&, Texture light, float exposure)>;
  Texture draw(Frame& frame, const Eye& eye, float moment, const Room::News& news, const After& instead = {});
  /** What moves in the room. It has to stay there; nullptr: nothing does. */
  void things(Movers* movers_) { movers = movers_; }
  /** Fire, smoke and the like in it, the same way. */
  void effects(Effects* effects_) { shows = effects_; }
  /** Whether all shadows and reflections are as they should be by now. */
  bool settled() const;
  /** How many lux the fires give where one looks from, about. */
  float firelight(Vec3 eye) const;

private:
  struct Scene;
  struct Lens { std::array<float, 4> eye, ahead, right, up; };
  struct Zone { bool stale = true; int times = 0; float usual = 0; };     // what it reflects: is it out of date, how often it was drawn, and what most of it got then
  struct Bulb { bool stale = true, drawn = false; };

  void fit();
  void take(const Room::News& news);
  void fade(float seconds);
  void mixLight(Frame& frame);
  void sunShadow(Frame& frame);
  void sunClose(Frame& frame, Vec3 middle);
  void lampShadow(Frame& frame, Vec3 eye);
  void farFrom(Frame& frame, Vec3 at, const Box& all, int place);       // how far everything is from there, into that place of `bulbs`
  void burn(Frame& frame, float seconds);
  void movedShadow(Frame& frame);
  void beamShadow(Frame& frame);
  void moving(Picture& picture, const Scene& told, bool glass) const;
  void marks(Picture& picture, const Mat4& view) const;
  void points(Picture& picture, const Mat4& view, const Eye& eye, float exposure) const;
  void tellSways(Picture& picture) const;
  void reflect(Frame& frame);
  void mirror(Frame& frame, const Eye& eye, float seconds);
  std::array<float, 4> groundBox() const;
  Scene scene(const Sight& sight) const;
  int tellBulbs(Picture& picture, const Mat4& view, bool beams = false) const;        // gives how many slots their shadows take. Those that light anything in it
  void begin(Picture& picture, const Scene& told, bool grass = false, bool plain = true) const;       // plain: with the shadows that are known, and beams
  void world(Picture& picture, const Lens& lens, float squeeze, float much = 1) const;
  void mist(Frame& frame, const Lens& lens);
  static Lens lensOf(const Eye& eye);

  Window& window;
  Room& room;
  Daylight& daylight;
  const StoredRoom& about;
  const Detail detail;
  const Lawn lawn;

  Movers* movers = nullptr;
  Effects* shows = nullptr;
  Room::Programs programs{}, lean{}, moves{};              // lean: when all shadows are known, much quicker
  Program movedOnly, movedEarly, movedBlind, mark, dotted, solidEarly, shadows, calm, solidBlind, solidOnly, far, unfold, light, outside, roughen, creases, even, plainly, misty, shrink, finish, smooth, larger;
  Texture noise, soft, softBefore, ground, shade, sun, sunStill, sunNear, bulbs, bulbCube, bulbDepth, raw, rawPainted, rawFlat, rawDepth, rooms;       // the same size throughout
  Texture known, knownRaw, knownRough, knownEven; // the shadows of the sun and of lamps on what is seen, four in each layer: see shadows.frag
  Texture painted, paintedDepth, resolved, early, facing, creased, evened, open, fogged, shown, last;          // as large as is drawn
  Texture mirrorPainted, mirrorDepth, mirrored;   // half of that: what the pane in `pane` mirrors
  std::optional<Room::Pane> pane; float paneShare = 0; bool paneFading = false; std::array<float, 4> paneCrop{0, 0, 1, 1}; Mat4 paneSees{};      // share: how much of it is seen; crop: middle and half size, in the picture
  Texture whole;                                  // and as large as the window, if that is larger
  std::array<Texture, 5> glows{};
  std::array<Texture, Movers::BEAMS> beamEach{}; std::array<Mat4, Movers::BEAMS> beamView{};
  Mat4 sunNearView; bool beamsMade = false, beamTurn = false; std::array<std::optional<Movers::Beam>, Movers::BEAMS> beamDrawn{};
  bool sunFresh = false;                          // the finer picture of the sun, without what moves, is new
  int wide = 0, high = 0, fullWide = 0, fullHigh = 0;

  std::array<Vec3, CHANNELS> mixedDay{}, mixedBulbs{}; bool mixed = false;
  /** While better light fades in: how far that is, 1 when it is there; and what was there before it. */
  struct Fading { float part = 1; int step = 0; std::vector<std::uint8_t> shade, shadeTo, ground, groundTo; } fading;
  bool sunStale = true; Vec3 sunDrawn; int sunWait = 0; Mat4 sunView; float sunDeep = 1, sunWide = 1; bool sunThere = false;
  Mat4 sunDrawnView; Vec3 nearAt; std::array<float, 4> nearBox{};        // the finer one: where its middle was wished, and see scene.glsl
  std::vector<Bulb> bulbStates;
  /** What of the effects gives so much light that it lights the room. one: its number, -1: none. back: what walls, floor and ceiling throw back, each as much as the other; only in a room. */
  struct Fire { int one = -1; Vec3 at, light, back; float wide = 0.1f, reach = 1, burns = 0; int zone = -1; bool seen = false; };
  static constexpr std::size_t FIRES = 2;
  std::array<Fire, FIRES> fires{};
  std::vector<Zone> zones; int reflecting = -1, step = 0; float usualThen = 0;
  float day = -1, lamp = -1, outer = -1;          // what the reflections were drawn in
  float now = 0;                                  // seconds
  float fallen = 0;                               // how far the rain has come down, m: added up, so another speed never makes it jump
  float dripped = 0;                              // and how long drops have been landing: stands still when it is dry
};

}  // namespace engine
