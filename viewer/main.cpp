// A window to look at what the engine draws, flying around in it.
//
//   viewer                               a floor of lines
//   viewer <room folder> <textures>      a room of the asset library's room maker
//
// and then, in any order:
//   --time <name>  --weather clear|clouds|light-drizzle|drizzle|light-rain|rain|heavy-rain|insane-rain|fog|banks  --lamps steady|flicker|dim|fade|dark|storm
//   --at x,y,z  --look x,y,z  --size 1600x1000
//   --picture <file.png>                 draws one finished picture without a window, saves it and stops
//
// Keys: T the next time of day, R the next weather, F full screen.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <exception>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>

#include "engine/camera.h"
#include "engine/daylight.h"
#include "engine/grid.h"
#include "engine/image.h"
#include "engine/look.h"
#include "engine/platform.h"
#include "engine/room.h"

namespace {

const std::map<std::string, engine::Weather> WEATHERS{{"clear", engine::Weather::Clear}, {"clouds", engine::Weather::Clouds}, {"light-drizzle", engine::Weather::LightDrizzle}, {"drizzle", engine::Weather::Drizzle}, {"light-rain", engine::Weather::LightRain}, {"rain", engine::Weather::Rain}, {"heavy-rain", engine::Weather::HeavyRain}, {"insane-rain", engine::Weather::InsaneRain}, {"fog", engine::Weather::Fog}, {"banks", engine::Weather::Banks}};
const std::map<std::string, engine::Lamps> LAMPS{{"steady", engine::Lamps::Steady}, {"flicker", engine::Lamps::Flicker}, {"dim", engine::Lamps::Dim}, {"fade", engine::Lamps::Fade}, {"dark", engine::Lamps::Dark}, {"storm", engine::Lamps::Storm}};

struct Wishes {
  std::string room, textures, time, weather = "clear", lamps = "steady", picture;
  std::optional<engine::Vec3> at, look;
  int width = 1600, height = 1000;
};

engine::Vec3 place(const std::string& words) {
  engine::Vec3 found;
  if (std::sscanf(words.c_str(), "%f,%f,%f", &found.x, &found.y, &found.z) != 3) throw std::runtime_error(words + " is no place: it takes x,y,z");
  return found;
}

Wishes read(int many, char** words) {
  Wishes wishes;
  int plain = 0;
  for (int k = 1; k < many; k++) {
    const std::string word = words[k];
    if (!word.starts_with("--")) { (plain++ ? wishes.textures : wishes.room) = word; continue; }
    if (k + 1 >= many) throw std::runtime_error(word + " needs something after it");
    const std::string value = words[++k];
    if (word == "--time") wishes.time = value;
    else if (word == "--weather") wishes.weather = value;
    else if (word == "--lamps") wishes.lamps = value;
    else if (word == "--picture") wishes.picture = value;
    else if (word == "--at") wishes.at = place(value);
    else if (word == "--look") wishes.look = place(value);
    else if (word == "--size") { if (std::sscanf(value.c_str(), "%dx%d", &wishes.width, &wishes.height) != 2) throw std::runtime_error(value + " is no size"); }
    else throw std::runtime_error(word + " is not something the viewer knows");
  }
  if (plain != 0 && plain != 2) throw std::runtime_error("viewer [<room folder> <textures folder>]");
  if (!WEATHERS.contains(wishes.weather)) throw std::runtime_error("no such weather: " + wishes.weather);
  if (!LAMPS.contains(wishes.lamps)) throw std::runtime_error("no such lamps: " + wishes.lamps);
  return wishes;
}

}  // namespace

int main(int many, char** words) {
  try {
    const Wishes wishes = read(many, words);
    const bool still = !wishes.picture.empty();
    using Clock = std::chrono::steady_clock;
    const auto began = Clock::now();
    const auto since = [&] { return std::chrono::duration<double>(Clock::now() - began).count(); };
    engine::Window window("Engine", wishes.width, wishes.height, still);
    std::printf("Drawing with %s\n", window.graphics().c_str());

    std::optional<engine::Grid> grid;
    std::optional<engine::Texture> sheet; int sheetWide = 0, sheetHigh = 0;
    std::optional<engine::Room> room;
    std::optional<engine::Daylight> light;
    std::optional<engine::Look> look;
    engine::Camera camera;
    std::string weather = wishes.weather;
    if (!wishes.room.empty()) {
      room.emplace(window, wishes.room, wishes.textures);
      light.emplace(room->about());
      if (!wishes.time.empty() || weather != "clear") light->turnTo(wishes.time.empty() ? light->time() : wishes.time, WEATHERS.at(weather));
      light->lamps(LAMPS.at(wishes.lamps));
      look.emplace(window, *room, *light);
      camera = room->start();
    } else grid.emplace(window);
    if (wishes.at) camera.at = *wishes.at;
    if (wishes.look) { const engine::Vec3 way = *wishes.look - camera.at; camera.yaw = std::atan2(way.y, way.x); camera.pitch = std::atan2(way.z, std::hypot(way.x, way.y)); }
    std::printf("Ready to fly after %.2f s\n", since());
    std::fflush(stdout);

    engine::FreeFlight flight;
    bool rough = false, fine = false;
    int frames = 0;
    auto last = Clock::now();
    while (window.update()) {
      const auto now = Clock::now();
      const float seconds = still ? 1 / 60.0f : std::min(std::chrono::duration<float>(now - last).count(), 0.05f);
      last = now;
      const engine::Input& input = window.input();
      if (input.pressed(engine::Key::F)) window.fullScreen(!window.fullScreen());
      const engine::Vec3 was = camera.at;
      flight.update(camera, input, seconds);
      engine::Texture done;
      if (room) {
        camera.at = room->go(was, camera.at);
        if (input.pressed(engine::Key::T) || input.pressed(engine::Key::R)) {
          const auto& times = room->about().times;
          auto at = std::find_if(times.begin(), times.end(), [&](const engine::Time& one) { return one.name == light->time(); });
          if (input.pressed(engine::Key::T) && ++at == times.end()) at = times.begin();
          if (input.pressed(engine::Key::R)) { auto next = WEATHERS.find(weather); if (++next == WEATHERS.end()) next = WEATHERS.begin(); weather = next->first; }
          light->turnTo(at->name, WEATHERS.at(weather));
          std::printf("%s, %s\n", at->name.c_str(), weather.c_str());
        }
        const float shape = static_cast<float>(window.width()) / static_cast<float>(std::max(window.height(), 1));
        const engine::Room::News& news = room->update({camera.view(shape), camera.at, 2 * camera.tall(shape) / static_cast<float>(std::max(window.height(), 1))});
        if (!news.samples.empty()) light->take(news.samples);
        light->update(seconds, camera.at);
        window.draw([&](engine::Frame& frame) { frame.show(done = look->draw(frame, camera, static_cast<float>(since()), news)); });
        if (!fine) {                              // says once how long it took
          const engine::Room::State state = room->state();
          if (state.rough && !rough) std::printf("All of it there, roughly, after %.2f s\n", since());
          if (state.fine) std::printf("As good as can be seen from here after %.2f s, %zu MB on the graphics card\n", since(), state.bytes >> 20);
          rough = state.rough; fine = state.fine;
        }
        std::fflush(stdout);
      } else {
        camera.at.z = std::max(camera.at.z, 0.05f);                      // the floor
        if (!sheet || sheetWide != window.width() || sheetHigh != window.height()) {
          if (sheet) window.drop(*sheet);
          sheetWide = window.width(); sheetHigh = window.height();
          sheet = window.texture({.width = sheetWide, .height = sheetHigh, .dots = engine::Dots::Plain, .drawn = true});
        }
        done = *sheet;
        constexpr engine::Colour BACK{0.05f, 0.09f, 0.14f};
        window.draw([&](engine::Frame& frame) {
          frame.draw({.colour = done, .clear = {{BACK.r, BACK.g, BACK.b, 1}}}, [&](engine::Picture& picture) { grid->draw(picture, camera, static_cast<float>(sheetWide) / static_cast<float>(std::max(sheetHigh, 1)), BACK); });
          frame.show(done);
        });
      }
      if (still && ++frames > 300 && (!room || (fine && look->settled()) || frames > 3000)) {          // eyes need a few seconds too
        if (room && !(fine && look->settled())) std::printf("Not all of it was there yet\n");
        engine::writePng(wishes.picture, window.width(), window.height(), window.dots(done));
        std::printf("Saved %s after %.2f s and %d frames\n", wishes.picture.c_str(), since(), frames);
        return 0;
      }
    }
  } catch (const std::exception& problem) {
    std::fprintf(stderr, "%s\n", problem.what());
    return 1;
  }
  return 0;
}
