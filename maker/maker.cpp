#include "maker.h"

#include <chrono>
#include <filesystem>
#include <memory>
#include <mutex>

#include "finished.h"
#include "looks.h"
#include "room.h"

struct Maker {
  explicit Maker(const std::string& from) : folder(from), parts(from) {}
  /** Everything in full detail, first needed when a whole room is made. */
  const maker::Fine& whole() {
    const std::lock_guard<std::mutex> one(busy);
    if (!fine) fine = std::make_unique<maker::Fine>(folder);
    return *fine;
  }
  const std::string folder;
  const maker::Parts parts;
private:
  std::mutex busy;
  std::unique_ptr<maker::Fine> fine;
};
struct MakerRoom { std::string json; std::vector<double> places; std::uint64_t first, last; };
struct MakerDressed { std::string json; };

namespace {

thread_local std::string problem;

/** Nothing that goes wrong may leave a C function. */
template <class Do> auto safely(Do what) -> decltype(what()) {
  try { problem.clear(); return what(); }
  catch (const std::exception& wrong) { problem = wrong.what(); }
  catch (...) { problem = "something went wrong"; }
  return {};
}
std::string textOf(const char* text) { return text ? text : ""; }

}  // namespace

extern "C" {

const char* maker_problem(void) { return problem.c_str(); }

Maker* maker_new(const char* folder) { return safely([&] { return new Maker(textOf(folder)); }); }
void maker_free(Maker* all) { delete all; }

MakerRoom* maker_make(Maker* all, const char* kind, const char* seed, const char* condition, const char* size, const char* clutter, const char* layout, const char* garden, const char* upkeep) {
  return safely([&] {
    const maker::Room room(all->parts, {textOf(kind), textOf(seed), textOf(condition), textOf(size), textOf(clutter), textOf(layout), textOf(garden), textOf(upkeep)});
    return new MakerRoom{room.json(), room.itemPlaces(), room.first, dice_of(room.fast)};
  });
}
void maker_room_free(MakerRoom* room) { delete room; }
const char* maker_room_json(const MakerRoom* room) { return room->json.c_str(); }
size_t maker_room_places(const MakerRoom* room, const double** places) { *places = room->places.data(); return room->places.size() / 12; }
uint64_t maker_room_first(const MakerRoom* room) { return room->first; }
uint64_t maker_room_last(const MakerRoom* room) { return room->last; }

MakerDressed* maker_dress(const Maker* all, const char* name, int variant, const char* const* recipes, size_t many, int64_t look, int lamp, const double* colour, double power) {
  return safely([&] {
    const std::vector<std::string> made(recipes, recipes + many);
    std::optional<maker::Lamp> light;
    if (lamp) light = maker::Lamp{lamp == 1, colour ? maker::Value(maker::Triple{colour[0], colour[1], colour[2]}) : maker::Value(), power};
    std::string out = "[";
    for (const auto& one : maker::dressed(textOf(name), variant, made, look, light, all->parts.prints())) { if (out.size() > 1) out += ", "; out += one; }
    return new MakerDressed{out + "]"};
  });
}
const char* maker_dressed_json(const MakerDressed* dressed) { return dressed->json.c_str(); }
void maker_dressed_free(MakerDressed* dressed) { delete dressed; }

int maker_build(Maker* all, const char* folder, const char* kind, const char* seed, const char* condition, const char* size, const char* clutter, const char* layout, const char* garden,
                const char* upkeep, int rough, MakerTold told, void* user) {
  using Clock = std::chrono::steady_clock;
  const auto began = Clock::now();
  const maker::Told say = [&](const maker::Value::Dict& words) { if (told) told(maker::Value(words).json().c_str(), user); };
  const bool made = safely([&] {
    const std::filesystem::path to = std::filesystem::absolute(textOf(folder)).lexically_normal();
    const std::string name = (to.has_filename() ? to : to.parent_path()).filename().string();
    maker::Value::Dict sums;
    double placed = 0, lit = 0;
    maker::Early early;
    if (rough) early = [&](const maker::Finished& room, bool first) {
      if (first) maker::store(room, to.string()); else maker::relight(room, to.string());
      say({{first ? "rough" : "better", room.sums.front().second}});
    };
    {
      const maker::Finished room = maker::build(all->parts, all->whole(), {textOf(kind), textOf(seed), textOf(condition), textOf(size), textOf(clutter), textOf(layout), textOf(garden), textOf(upkeep)}, name, say, early);
      if (rough) maker::relight(room, to.string());
      else maker::store(room, to.string());
      sums = room.sums; placed = room.placed; lit = room.lit;
    }
    sums.emplace_back("seconds", maker::Value::List{maker::rounded(placed, 1), maker::rounded(lit, 1), maker::rounded(std::chrono::duration<double>(Clock::now() - began).count(), 1)});
    say(sums);
    return true;
  });
  if (!made) { const std::string why = problem; safely([&] { say({{"failed", why}}); return 0; }); problem = why; }
  return made ? 1 : 0;
}

}  // extern "C"
