// Looks at a machine from all sides, such as a droid of the asset library. Its sections are swapped in as their files change,
// while it runs. So is this half of the viewer, see model_show.h.
//
//   model_viewer <folder with .part files> [--joint bone:z:least:most] [--size 1600x1000]
//   and for one picture without a window:  --picture file.png  --from yaw,pitch  --at x,y,z  --near 2  --turned degrees,degrees,...  --moment seconds
//
// Middle mouse button: turns it. With Shift: moves it. The wheel: nearer and further away. A and D: turn the joint; W and S, then
// Q and E, the arrows up and down, left and right: turn the first four that its sections name themselves.
// R: back to the start. F: full screen. The button at the right bottom: goes round it, as if it were on display.
// The panel at the left top has sliders for the joints that its sections give a name; its headings fold. --fold heading: starts
// with that one folded.
// --rotate on: starts with that; in a picture, on or off shows the button.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "engine/button.h"
#include "engine/image.h"
#include "engine/machine.h"
#include "engine/orbit.h"
#include "engine/panel.h"
#include "engine/platform.h"
#include "engine/studio.h"
#include "viewer/model_show.h"

namespace {

constexpr float DEGREE = 3.14159265f / 180;
constexpr float SPEED = 55;                       // degrees a second a joint turns
constexpr float ROUND = 20;                       // degrees a second it goes round
constexpr float LIT = 0.9f;                       // seconds a new section lights up

struct Wishes {
  std::string folder, picture; std::vector<engine::Machine::Joint> joints; std::vector<float> turned;       // turned: one after the other, as in Turned
  float yaw = 50, pitch = -8, nearer = 1, moment = 2;
  std::optional<engine::Vec3> at;
  std::optional<bool> rotate;
  std::set<std::string> folded;
  std::optional<std::array<float, 5>> stand;
  int width = 1400, height = 1000;
};

Wishes read(const std::vector<std::string>& words) {
  Wishes wishes;
  for (std::size_t k = 0; k < words.size(); k++) {
    const std::string word = words[k];
    if (!word.starts_with("--")) { wishes.folder = word; continue; }
    if (k + 1 >= words.size()) throw std::runtime_error(word + " needs something after it");
    const std::string value = words[++k];
    bool good = true;
    if (word == "--picture") wishes.picture = value;
    else if (word == "--size") good = std::sscanf(value.c_str(), "%dx%d", &wishes.width, &wishes.height) == 2;
    else if (word == "--from") good = std::sscanf(value.c_str(), "%f,%f", &wishes.yaw, &wishes.pitch) == 2;
    else if (word == "--at") { engine::Vec3 at; good = std::sscanf(value.c_str(), "%f,%f,%f", &at.x, &at.y, &at.z) == 3; wishes.at = at; }
    else if (word == "--stand") { std::array<float, 5> s; good = std::sscanf(value.c_str(), "%f,%f,%f,%f,%f", &s[0], &s[1], &s[2], &s[3], &s[4]) == 5; wishes.stand = s; }
    else if (word == "--near") good = std::sscanf(value.c_str(), "%f", &wishes.nearer) == 1 && wishes.nearer > 0;
    else if (word == "--fold") wishes.folded.insert(value);
    else if (word == "--rotate") { good = value == "on" || value == "off"; wishes.rotate = value == "on"; }
    else if (word == "--turned") {
      for (std::size_t from = 0; good && from <= value.size();) { float one = 0; good = std::sscanf(value.c_str() + from, "%f", &one) == 1; wishes.turned.push_back(one); from = std::min(value.find(',', from), value.size()) + 1; }
    }
    else if (word == "--moment") good = std::sscanf(value.c_str(), "%f", &wishes.moment) == 1;
    else if (word == "--joint") {
      const std::size_t end = value.find(':');
      engine::Machine::Joint joint;
      good = end != std::string::npos && std::sscanf(value.c_str() + end, ":%c:%f:%f", &joint.axis, &joint.least, &joint.most) == 3;
      joint.bone = value.substr(0, end); wishes.joints.push_back(joint);
    } else throw std::runtime_error(word + " is not something the viewer knows");
    if (!good) throw std::runtime_error(word + " can't be " + value);
  }
  if (wishes.folder.empty()) throw std::runtime_error("model_viewer <folder with .part files>");
  while (wishes.folder.ends_with('/')) wishes.folder.pop_back();
  return wishes;
}

std::string nameOf(const std::string& path) { const std::size_t from = path.find_last_of('/') + 1; return path.substr(from, path.find_last_of('.') - from); }

/** A joint, and how far it is turned now. */
struct Turned { engine::Machine::Joint joint; float by = 0; };
constexpr std::array<std::array<engine::Key, 2>, 5> KEYS{{{engine::Key::A, engine::Key::D}, {engine::Key::W, engine::Key::S}, {engine::Key::Q, engine::Key::E}, {engine::Key::Up, engine::Key::Down}, {engine::Key::Left, engine::Key::Right}}};   // for the first of them, the second and so on

}  // namespace

static After showModel(engine::Window& window, std::vector<std::string>& words, bool (*newer)()) {
  try {
    const Wishes wishes = read(words);
    const bool still = !wishes.picture.empty();
    const std::string title = nameOf(wishes.folder + ".");
    window.title(title);
    engine::Machine machine(window, wishes.folder);
    const std::size_t expected = engine::filesIn(wishes.folder, ".part").size();
    engine::Studio studio(window);
    engine::Orbit orbit;
    engine::Button rotate(window); rotate.on = wishes.rotate.value_or(false);
    engine::Panel panel(window); panel.folded = wishes.folded;
    const auto start = [&](float nearer = 1) { const engine::Box box = machine.around(); orbit.start(wishes.at.value_or((box.low + box.high) * 0.5f), length(box.high - box.low) * 0.5f / nearer, wishes.yaw * DEGREE, wishes.pitch * DEGREE); };

    using Clock = std::chrono::steady_clock;
    const auto began = Clock::now(); auto last = began;
    std::map<std::string, float> fresh; std::map<std::string, std::uint32_t> numbers;
    std::vector<Turned> joints; long tick = -1; int wide = 0, high = 0;
    bool there = false, moved = true, view = true;
    std::string trouble;
    const auto turn = [&] {
      std::map<std::string, engine::Vec3> all;
      for (const auto& [joint, by] : joints) { engine::Vec3& bone = all[joint.bone]; (joint.axis == 'x' ? bone.x : joint.axis == 'y' ? bone.y : bone.z) = by * DEGREE; }
      for (const auto& [bone, by] : all) {
        machine.turn(bone, by);
        if (bone.ends_with(".L") && !all.contains(bone.substr(0, bone.size() - 1) + "R")) machine.turn(bone.substr(0, bone.size() - 1) + "R", {by.x, -by.y, -by.z});      // the other of a pair does the same, mirrored
      }
      moved = true;
    };
    // Those asked for, then those its sections name. One that was there before stays as far as it is.
    const auto listJoints = [&] {
      std::vector<Turned> now;
      const auto add = [&](const engine::Machine::Joint& one) {
        const auto same = [&](const Turned& other) { return other.joint.bone == one.bone && other.joint.axis == one.axis; };
        if (const auto known = std::find_if(now.begin(), now.end(), same); known != now.end()) { if (!one.name.empty()) known->joint = one; return; }
        const auto before = std::find_if(joints.begin(), joints.end(), same);
        const float by = before != joints.end() ? before->by : !there && now.size() < wishes.turned.size() ? wishes.turned[now.size()] : 0;
        now.push_back({one, by});
      };
      for (const auto& one : wishes.joints) add(one);
      for (const auto& [path, section] : machine.sections()) for (const auto& one : section.joints) add(one);
      for (Turned& one : now) one.by = std::clamp(one.by, one.joint.least, one.joint.most);
      joints = std::move(now);
    };
    const auto sliders = [&] {
      std::vector<engine::Panel::Slider> made;
      for (Turned& one : joints) if (!one.joint.name.empty()) made.push_back({one.joint.group, one.joint.name, one.joint.least, one.joint.most, &one.by});
      return made;
    };
    while (window.update()) {
      const auto now = Clock::now();
      const float passed = std::chrono::duration<float>(now - last).count(), seconds = std::min(passed, 0.05f);
      const double moment = std::chrono::duration<double>(now - began).count();
      const engine::Input& input = window.input();
      last = now;

      if (machine.update(passed)) {
        for (const auto& [path, section] : machine.sections()) {
          const auto mesh = static_cast<std::uint32_t>(section.mesh.number);
          const auto known = numbers.find(path);
          if (known != numbers.end() && known->second == mesh) continue;
          numbers[path] = mesh;
          if (there) { fresh[path] = 1; window.title(title + " - new: " + nameOf(path)); std::printf("New: %s\n", nameOf(path).c_str()); std::fflush(stdout); }
        }
        if (there || machine.sections().size() >= expected) listJoints();
        turn();
        if (!there && machine.sections().size() >= expected) { there = true; start(wishes.nearer); if (wishes.stand) orbit.stand(*wishes.stand); }
      }
      if (machine.trouble() != trouble) { trouble = machine.trouble(); if (!trouble.empty()) { window.title(title + " - " + trouble); std::fprintf(stderr, "%s\n", trouble.c_str()); if (!there) throw std::runtime_error(trouble); } }
      if (!there) { window.rest(0.01f); continue; }

      if (still) {
        engine::Texture done;
        const float shape = static_cast<float>(window.width()) / static_cast<float>(window.height());
        window.draw([&](engine::Frame& frame) { done = studio.draw(frame, machine, orbit.eye(shape), wishes.moment, true, {}); if (wishes.rotate) rotate.draw(frame, done); frame.show(done); });
        engine::writePng(wishes.picture, window.width(), window.height(), window.dots(done));
        return After::Closed;
      }

      if (newer()) {
        const auto number = [](float one) { char text[32]; std::snprintf(text, sizeof text, "%.5f", static_cast<double>(one)); return std::string(text); };
        const std::array<float, 5> s = orbit.stand();
        words = {wishes.folder, "--stand", number(s[0]) + "," + number(s[1]) + "," + number(s[2]) + "," + number(s[3]) + "," + number(s[4]), "--rotate", rotate.on ? "on" : "off"};
        for (const auto& one : wishes.joints) { words.push_back("--joint"); words.push_back(one.bone + ":" + one.axis + ":" + number(one.least) + ":" + number(one.most)); }
        for (const std::string& one : panel.folded) { words.push_back("--fold"); words.push_back(one); }
        std::string turns;
        for (const Turned& one : joints) turns += (turns.empty() ? "" : ",") + number(one.by);
        if (!turns.empty()) { words.push_back("--turned"); words.push_back(turns); }
        return After::Newer;
      }

      if (input.pressed(engine::Key::F)) window.fullScreen(!window.fullScreen());
      if (input.pressed(engine::Key::R)) { start(); for (Turned& one : joints) one.by = 0; turn(); view = true; }
      for (std::size_t k = 0; k < std::min(joints.size(), KEYS.size()); k++) {
        Turned& one = joints[k];
        const float push = (input.held(KEYS[k][1]) ? 1.0f : 0.0f) - (input.held(KEYS[k][0]) ? 1.0f : 0.0f);
        float next = one.by + push * SPEED * seconds;
        if (one.joint.most - one.joint.least >= 360) next -= 360 * std::round(next / 360);       // all the way round, and on
        else next = std::clamp(next, one.joint.least, one.joint.most);
        if (push != 0 && next != one.by) { one.by = next; turn(); }
      }
      const std::vector<engine::Panel::Slider> slides = sliders();
      const engine::Panel::Answer panelled = panel.update(input, slides);
      if (panelled.moved) turn();
      view |= panelled.looks;
      engine::Input rest = input;
      if (panel.under()) rest.wheel = 0;          // the wheel over the panel is not meant for the model
      view |= orbit.update(rest, window.width(), window.height(), seconds, [&](engine::Vec3 from, engine::Vec3 way) { return machine.hit(from, way); });
      view |= rotate.update(input);
      if (rotate.on && !input.turn) { orbit.round(ROUND * DEGREE * seconds); view = true; }      // held by hand, it waits
      for (auto one = fresh.begin(); one != fresh.end();) if ((one->second -= seconds / LIT) <= 0) { one = fresh.erase(one); view = true; if (fresh.empty()) window.title(title); } else ++one;

      // Only drawn if it looks different: the graphics card has nothing to do while one just looks.
      float rate = 0;
      for (const auto& [path, section] : machine.sections()) for (const engine::Machine::Screen& one : section.screens) rate = std::max(rate, one.rate);
      const long beat = static_cast<long>(moment * static_cast<double>(rate));
      if (!view && !moved && fresh.empty() && beat == tick && wide == window.width() && high == window.height()) {
        const double next = rate > 0 ? static_cast<double>(beat + 1) / static_cast<double>(rate) - moment : 0.1;
        window.rest(static_cast<float>(std::clamp(next, 0.001, 0.1)));             // the mouse and keys end it at once
        continue;
      }
      tick = beat; wide = window.width(); high = window.height();
      const float shape = static_cast<float>(wide) / static_cast<float>(std::max(high, 1));
      const bool shadows = moved;
      bool drawn = false;
      window.draw([&](engine::Frame& frame) { const engine::Texture done = studio.draw(frame, machine, orbit.eye(shape), moment, shadows, fresh); panel.draw(frame, done, slides); rotate.draw(frame, done); frame.show(done); drawn = true; });
      if (drawn) view = moved = false;
    }
  } catch (const std::exception& problem) {
    std::fprintf(stderr, "%s\n", problem.what());
    return After::Failed;
  }
  return After::Closed;
}

extern "C" __attribute__((visibility("default"))) const Half half;
const Half half{PLATFORM, showModel};
