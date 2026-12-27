#include "embed/engine_view.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <exception>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "embed/guest.h"
#include "engine/camera.h"
#include "engine/daylight.h"
#include "engine/look.h"
#include "engine/platform.h"
#include "engine/room.h"

namespace {

using engine::Lamps, engine::Weather, engine::Key;
using Clock = std::chrono::steady_clock;

const std::map<std::string, Weather> WEATHERS{{"clear", Weather::Clear}, {"clouds", Weather::Clouds}, {"light-drizzle", Weather::LightDrizzle}, {"drizzle", Weather::Drizzle}, {"light-rain", Weather::LightRain}, {"rain", Weather::Rain}, {"heavy-rain", Weather::HeavyRain}, {"insane-rain", Weather::InsaneRain}, {"fog", Weather::Fog}, {"banks", Weather::Banks}};
const std::map<std::string, Lamps> LAMPS{{"steady", Lamps::Steady}, {"flicker", Lamps::Flicker}, {"dim", Lamps::Dim}, {"fade", Lamps::Fade}, {"dark", Lamps::Dark}, {"storm", Lamps::Storm}};
constexpr std::array<std::pair<int, Key>, 7> KEYS{{{ENGINE_AHEAD, Key::W}, {ENGINE_BACK, Key::S}, {ENGINE_LEFT, Key::A}, {ENGINE_RIGHT, Key::D}, {ENGINE_UP, Key::E}, {ENGINE_DOWN, Key::Q}, {ENGINE_FAST, Key::Shift}}};

constexpr float FRAME = 1 / 120.0f, CALM = 1 / 60.0f;      // seconds: no more pictures than that; and when one stands still in rain, so the graphics card stays cool
constexpr float STILL = 0.2f;                     // seconds without moving, and it is drawn as sharply as it can

/** Whether the light is so much alike that nobody sees the difference. */
bool alike(const engine::LightNow& a, const engine::LightNow& b) {
  const auto near = [](float x, float y) { return std::abs(x - y) <= 0.001f * std::max(std::abs(x), std::abs(y)); };
  const auto both = [&](engine::Vec3 x, engine::Vec3 y) { return near(x.x, y.x) && near(x.y, y.y) && near(x.z, y.z); };
  for (std::size_t k = 0; k < engine::CHANNELS; k++) if (!both(a.day[k], b.day[k]) || !both(a.bulbs[k], b.bulbs[k])) return false;
  return near(a.exposure, b.exposure) && near(a.outer, b.outer) && near(a.glow, b.glow) && both(a.tint, b.tint) && both(a.sunColour, b.sunColour);
}

/** What each of the three is made of. How wide a lamp's picture is, the shaders know by heart, so it stays. */
struct Grade { engine::Detail look; engine::Fineness room; };
constexpr std::array<Grade, 3> GRADES{{{{.samples = 2, .sun = 2048, .sunNear = 2048, .reflection = 128, .panes = false}, {3, 512, 0}}, {{.samples = 4, .sun = 4096, .sunNear = 4096, .reflection = 256}, {1.7f, 1024, 0.75f}}, {{}, {}}}};

struct Picture { std::vector<std::uint8_t> dots; int width = 0, height = 0; bool moving = false; };

}  // namespace

struct engine_view {
  explicit engine_view(engine_told told_, engine::Guest* guest_) : told(told_), guest(guest_), thread([this] { run(); }) {}
  ~engine_view() {
    change([&] { stop = true; });
    thread.join();
  }

  template <typename Do> void change(Do&& make) {
    { const std::lock_guard held(lock); make(); }
    news.notify_all();
  }

  const engine_told told;
  engine::Guest* const guest;                     // or none
  std::mutex lock;
  std::condition_variable news;

  // What the app wants; behind the lock, like all up to the thread.
  struct Wish { std::string folder, textures, time, weather = "clear", lamps = "steady"; bool evening = false; int room = 0, light = 0, lamp = 0, relit = 0, detail = 2; } wish;
  struct Effect { std::string file; engine::Effects::How how; };
  std::vector<Effect> effects;                    // to be started
  int wide = 0, high = 0;
  bool stop = false, rest = false;
  bool looking = false; int keys = 0; float right = 0, down = 0, wheel = 0;
  float time = 0; int memory = 0;                 // of the last pictures: ms, and MB in use
  Picture ready, shown; bool fresh = false;       // ready: not asked for yet, if it is fresh

private:
  struct { std::string folder; engine::Camera camera; } here;       // where one was last, for when the same room comes again
  std::thread thread;

  void run() {
    int opened = 0;
    for (;;) {
      Wish now;
      {
        std::unique_lock held(lock);
        news.wait(held, [&] { return stop || (wish.room != opened && wide > 0 && !rest); });
        if (stop) return;
        now = wish;
      }
      opened = now.room;
      try { show(now); }
      catch (const std::exception& problem) { told(ENGINE_FAILED, problem.what()); }
    }
  }

  /** Whether all this is over: the app stops, or wants another room. */
  bool over(const Wish& now) const { return stop || wish.room != now.room; }

  static void turn(engine::Daylight& light, const engine::StoredRoom& about, const std::string& own, const Wish& now) {
    const bool has = std::any_of(about.times.begin(), about.times.end(), [&](const engine::Time& one) { return one.name == now.time; });
    const auto weather = WEATHERS.find(now.weather);
    light.turnTo(has ? now.time : own, weather == WEATHERS.end() ? Weather::Clear : weather->second);
  }
  static void set(engine::Daylight& light, const Wish& now) {
    const auto kind = LAMPS.find(now.lamps);
    light.lamps(kind == LAMPS.end() ? Lamps::Steady : kind->second, now.evening);
  }

  /** One room, until another is wanted. All it had on the graphics card goes with it. */
  void show(Wish now) {
    engine::Window window("", 1, 1, true);
    const Grade& grade = GRADES[static_cast<std::size_t>(std::clamp(now.detail, 0, 2))];
    engine::Room room(window, now.folder, now.textures, grade.room);
    engine::Daylight light(room.about());
    engine::Camera camera = here.folder == now.folder ? here.camera : room.start();
    here.folder = now.folder;
    const std::string own = light.time();
    turn(light, room.about(), own, now);
    light.update(1000, camera.at);                // at once: nothing to fade from
    set(light, now);
    engine::Look look(window, room, light, grade.look);
    engine::Effects effects_(window);
    look.effects(&effects_);
    struct Visit {                                // it goes before the room does, whatever happens
      engine::Guest* guest;
      Visit(engine::Guest* guest_, const engine::Guest::Place& place) : guest(guest_) { if (guest) guest->opened(place); }
      ~Visit() { if (guest) guest->closing(); }
      Visit(const Visit&) = delete;
      Visit& operator=(const Visit&) = delete;
    } visit(guest, {window, room, light, look, effects_});
    engine::FreeFlight flight;
    engine::LightNow drawn;
    Picture next;
    bool told_ = false, first = true, lit = false, shaped = false;
    int drawnWide = 0, drawnHigh = 0;
    struct Coming { int width, height; bool moving; Clock::time_point from; };
    std::deque<Coming> coming;                    // drawn, but not handed over yet: while one comes back from the graphics card, it already draws the next
    float still = 1;
    const auto began = Clock::now();
    auto last = began, before = began, timed = began;
    bool exact = false, otherEye = false, burning = false;

    for (;;) {
      engine::Input input;
      int width, height;
      std::vector<Effect> begins;
      {
        std::unique_lock held(lock);
        if (rest) {
          news.wait(held, [&] { return !rest || over(now); });
          last = Clock::now();
        }
        news.wait_until(held, last + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(FRAME)), [&] { return over(now); });
        if (over(now)) return;
        if (rest) continue;
        if (wish.light != now.light) { now.time = wish.time; now.weather = wish.weather; now.light = wish.light; turn(light, room.about(), own, now); }
        if (wish.lamp != now.lamp) { now.lamps = wish.lamps; now.evening = wish.evening; now.lamp = wish.lamp; set(light, now); first = true; }
        if (wish.relit != now.relit) { now.relit = wish.relit; room.again(); }
        input.look = looking;
        for (const auto& [bit, key] : KEYS) input.keys[static_cast<std::size_t>(key)] = keys & bit;
        input.mouseRight = std::exchange(right, 0.0f); input.mouseDown = std::exchange(down, 0.0f); input.wheel = std::exchange(wheel, 0.0f);
        width = wide; height = high;
        begins.swap(effects);
      }
      const auto start = Clock::now();
      const float seconds = std::min(std::chrono::duration<float>(start - last).count(), 0.05f);
      last = start;

      const int across = std::max(width, 2), tall = std::max(height, 2);      // always all of it: a picture that turns soft while moving is seen at once
      const engine::Guest::Seen seen = guest ? guest->frame(seconds, input, across, tall) : engine::Guest::Seen{};
      for (const Effect& one : begins) try { effects_.play(effects_.load(one.file), one.how); } catch (const std::exception& problem) { told(ENGINE_WRONG, problem.what()); }
      effects_.update(seconds);
      const bool burnt = std::exchange(burning, effects_.any());
      const engine::Camera was = camera;
      if (!seen.eye) {
        flight.update(camera, input, seconds);
        camera.at = room.go(was.at, camera.at);
      }
      here.camera = camera;
      const engine::Vec3 off = camera.at - was.at;
      const bool moved = engine::length(off) > 1e-5f || std::abs(camera.yaw - was.yaw) + std::abs(camera.pitch - was.pitch) > 1e-5f || seen.changed || seen.eye.has_value() != otherEye;
      otherEye = seen.eye.has_value();
      still = moved ? 0 : still + seconds;
      const int wide_ = seen.width ? seen.width : across, high_ = seen.height ? seen.height : tall;
      window.size(wide_, high_);

      const engine::Eye eye = seen.eye ? *seen.eye : camera.eye(static_cast<float>(across) / static_cast<float>(tall));
      const engine::Room::News& came = room.update({engine::viewOf(eye), eye.at, 2 * engine::length(eye.up) / static_cast<float>(high_), false, true});
      if (!came.samples.empty()) light.take(came.samples);
      if (came.relit) { light.anew(); if (guest) guest->relit(); }
      lit = lit || !came.samples.empty(); shaped = shaped || came.shapes;
      light.burning(look.firelight(eye.at));
      light.update(seconds, eye.at);
      const engine::Air& air = light.now().air;
      const bool newer = !came.pieces.empty() || came.shapes || came.pictures || came.light || !came.samples.empty();
      const bool dirty = first || moved || newer || burning || burnt || across != drawnWide || tall != drawnHigh || air.rain + air.banks > 0.01f || light.now().turning
        || !look.settled() || !alike(light.now(), drawn);
      if (!dirty && coming.empty()) continue;     // a still view in steady light costs nothing
      if (dirty) {
        // Until the first walls and the real light are there, some tenths of a second, it would be an empty sky and far too bright or dark.
        const bool early = !(lit && shaped) && start - began < std::chrono::seconds(2);
        engine::Texture done;
        window.draw([&](engine::Frame& frame) { done = look.draw(frame, eye, std::chrono::duration<float>(start - began).count(), came, seen.after); }, !early);
        if (early) continue;
        window.ask(done);
        coming.push_back({across, tall, still <= STILL, start});
        drawn = light.now(); first = false; drawnWide = across; drawnHigh = tall;
        if (coming.size() < 2 && start - timed < std::chrono::milliseconds(500)) continue;      // now and then one by itself, or it is never seen how long one takes
      }
      const bool waited = window.answer(next.dots);
      next.width = coming.front().width; next.height = coming.front().height; next.moving = coming.front().moving;
      const auto there = Clock::now();
      // It only began once the one before was done. If it was not waited for, it was done some time ago, nobody knows when.
      const bool known = waited && (exact || coming.front().from >= before);
      const float took = std::chrono::duration<float, std::milli>(there - std::max(coming.front().from, before)).count();
      before = there; exact = waited;
      if (known) timed = there;
      coming.pop_front();
      {
        std::unique_lock held(lock);
        if (known) time += (took - time) * (time > 0 ? 0.1f : 1.0f);
        memory = static_cast<int>(window.memory() >> 20);
        news.wait(held, [&] { return !fresh || rest || over(now); });        // the app has not shown the last one yet
        if (over(now)) return;
        std::swap(ready, next); fresh = true;
      }
      news.notify_all();
      told(ENGINE_PICTURE, "");
      if (!std::exchange(told_, true)) told(ENGINE_READY, "");
    }
  }
};

engine_view* engine_view_start(engine_told told) { return new engine_view(told, nullptr); }
engine_view* engine_view_start_with(engine_told told, engine::Guest* guest) { return new engine_view(told, guest); }
void engine_view_end(engine_view* view) { delete view; }
void engine_view_open(engine_view* view, const char* folder, const char* textures) { view->change([&] { view->wish.folder = folder; view->wish.textures = textures; view->wish.room++; }); }
void engine_view_relit(engine_view* view) { view->change([&] { view->wish.relit++; }); }
void engine_view_light(engine_view* view, const char* time, const char* weather) { view->change([&] { view->wish.time = time; view->wish.weather = weather; view->wish.light++; }); }
void engine_view_lamps(engine_view* view, const char* kind, int evening) { view->change([&] { view->wish.lamps = kind; view->wish.evening = evening; view->wish.lamp++; }); }
void engine_view_effect(engine_view* view, const char* file, float x, float y, float z, float turned, float size, float bright) {
  view->change([&] { view->effects.push_back({file, {.at = {x, y, z}, .turned = turned, .size = size, .shines = bright / engine::BRIGHT}}); });
}
void engine_view_detail(engine_view* view, int detail) { view->change([&] { if (view->wish.detail == detail) return; view->wish.detail = detail; if (view->wish.room) view->wish.room++; }); }
void engine_view_figures(engine_view* view, float* time, int* memory) { const std::lock_guard held(view->lock); *time = view->time; *memory = view->memory; }
void engine_view_size(engine_view* view, int width, int height) { view->change([&] { view->wide = width; view->high = height; }); }
void engine_view_rest(engine_view* view, int on) { view->change([&] { view->rest = on; }); }
void engine_view_input(engine_view* view, int looking, int keys, float right, float down, float wheel) {
  view->change([&] { view->looking = looking; view->keys = keys; view->right += right; view->down += down; view->wheel += wheel; });
}
int engine_view_picture(engine_view* view, const std::uint8_t** dots, int* width, int* height, int* moving) {
  bool newer = false;
  view->change([&] { if ((newer = std::exchange(view->fresh, false))) std::swap(view->shown, view->ready); });
  const Picture& now = view->shown;               // only touched here
  *dots = now.dots.data(); *width = now.width; *height = now.height; *moving = now.moving;
  return newer ? 2 : now.width > 0;
}
