// Looks at a machine from all sides, such as a droid of the asset library. Its sections are swapped in as their files change,
// while it runs. So is this half of the viewer, see model_show.h.
//
//   model_viewer <folder with .part files> [--joint bone:z:least:most] [--size 1600x1000]
//   and for one picture without a window:  --picture file.png  --from yaw,pitch  --at x,y,z  --near 2  --turned degrees,degrees,...  --moment seconds
//
// Middle mouse button: turns it. With Shift: moves it. The wheel: nearer and further away. A and D: turn the joint; W and S, then
// Q and E, the arrows up and down, left and right: turn the first four that its sections name themselves.
// R: back to the start. F: full screen. The button at the right bottom: goes round it, as if it were on display.
// If the folder has numbered folders in it, those are versions of the model: the panel has a list of them. The newest one is shown,
// also when a newer one comes, unless another was picked. --version 2: starts with that one. A click with the right button on one is for
// renaming and deleting it, and they can be dragged into another order. The name is in the file "name" in its folder, the order in
// "order" beside them.
// The panel at the left top has sliders for the joints that its sections give a name; its headings fold. --fold heading: starts
// with that one folded.
// The panel at the right top switches the pieces that the model is made of on and off, one by one or all under a heading. --hide
// "Head/Jaw": starts without that one; --shut heading: with that heading folded. --menus on: a picture has both panels on it.
// --rotate on: starts with that; in a picture, on or off shows the button.
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "engine/button.h"
#include "engine/image.h"
#include "engine/machine.h"
#include "engine/orbit.h"
#include "engine/asking.h"
#include "engine/panel.h"
#include "engine/pen.h"
#include "engine/platform.h"
#include "engine/studio.h"
#include "engine/switches.h"
#include "viewer/model_show.h"

namespace {

constexpr float DEGREE = 3.14159265f / 180;
constexpr float SPEED = 55;                       // degrees a second a joint turns
constexpr float ROUND = 20;                       // degrees a second it goes round
constexpr float LIT = 0.9f;                       // seconds a new section lights up

struct Wishes {
  std::string folder, picture, version; std::vector<engine::Machine::Joint> joints; std::vector<float> turned;       // turned: one after the other, as in Turned
  float yaw = 50, pitch = -8, nearer = 1, moment = 2;
  std::optional<engine::Vec3> at;
  std::optional<bool> rotate;
  std::set<std::string> folded, shut;
  std::set<engine::Machine::Piece> hidden;
  bool menus = false;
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
    else if (word == "--version") wishes.version = value;
    else if (word == "--fold") wishes.folded.insert(value);
    else if (word == "--shut") wishes.shut.insert(value);
    else if (word == "--hide") { const std::size_t end = value.find('/'); good = end != std::string::npos; if (good) wishes.hidden.insert({value.substr(0, end), value.substr(end + 1)}); }
    else if (word == "--menus") { good = value == "on" || value == "off"; wishes.menus = value == "on"; }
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

/** The versions in a folder, in the order they were dragged into, with newer ones on top; none if the model itself is in it. */
std::vector<std::string> versionsIn(const std::string& folder) {
  std::vector<std::string> found;
  for (const std::string& path : engine::filesIn(folder, "")) {
    const std::string name = path.substr(path.find_last_of('/') + 1);
    if (!name.empty() && name.size() < 7 && std::all_of(name.begin(), name.end(), [](char one) { return one >= '0' && one <= '9'; }) && !engine::filesIn(path, ".part").empty()) found.push_back(name);
  }
  std::vector<std::string> order;
  std::ifstream file(folder + "/order");
  for (std::string one; std::getline(file, one);) order.push_back(one);
  const auto place = [&](const std::string& one) { return static_cast<int>(std::find(order.begin(), order.end(), one) - order.begin()); };
  std::sort(found.begin(), found.end(), [&](const std::string& a, const std::string& b) {
    const int last = static_cast<int>(order.size()), p = place(a) == last ? -1 : place(a), q = place(b) == last ? -1 : place(b);
    return p != q ? p < q : std::stoi(a) > std::stoi(b);
  });
  return found;
}

std::string newestOf(const std::vector<std::string>& versions) { return versions.empty() ? "" : *std::max_element(versions.begin(), versions.end(), [](const std::string& a, const std::string& b) { return std::stoi(a) < std::stoi(b); }); }

/** Written beside it first, so that there is never half of it. */
void write(const std::string& path, const std::string& words) {
  { std::ofstream file(path + ".new"); file << words; file.close(); if (!file) throw std::runtime_error("This can't be written: " + path); }
  std::filesystem::rename(path + ".new", path);
}

void putInOrder(const std::string& folder, const std::vector<std::string>& versions) {
  std::string words;
  for (const std::string& one : versions) words += one + "\n";
  write(folder + "/order", words);
}

/** To the trash of the desktop, from where it can be put back. See the freedesktop.org Trash specification. */
void throwAway(const std::string& path) {
  namespace files = std::filesystem;
  const files::path from = files::absolute(path).lexically_normal();
  const char *data = std::getenv("XDG_DATA_HOME"), *home = std::getenv("HOME");
  if (!(data && *data) && !home) throw std::runtime_error("There is no trash to put it in");
  const files::path trash = (data && *data ? files::path(data) : files::path(home) / ".local/share") / "Trash";
  files::create_directories(trash / "files"); files::create_directories(trash / "info");
  const std::string plain = from.parent_path().filename().string() + "-" + from.filename().string();
  std::string name = plain;
  for (int k = 2; files::exists(trash / "files" / name) || files::exists(trash / "info" / (name + ".trashinfo")); k++) name = plain + "-" + std::to_string(k);
  std::string told;
  for (const char one : from.string()) {
    if (std::isalnum(static_cast<unsigned char>(one)) || std::string_view("/-_.~").find(one) != std::string_view::npos) told += one;
    else { char code[4]; std::snprintf(code, sizeof code, "%%%02X", static_cast<unsigned>(static_cast<unsigned char>(one))); told += code; }
  }
  const std::time_t now = std::time(nullptr);
  char when[32]; std::strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%S", std::localtime(&now));
  const files::path info = trash / "info" / (name + ".trashinfo");
  write(info.string(), "[Trash Info]\nPath=" + told + "\nDeletionDate=" + when + "\n");
  try { files::rename(from, trash / "files" / name); } catch (...) { files::remove(info); throw; }
}

constexpr float NAME_WIDE = 224;                  // what fits in the list of the panel

/** What a version is called: what is in its file "name", or else its number. */
std::string calledIn(const std::string& folder, const std::string& version) {
  std::string name;
  if (std::ifstream file(folder + "/" + version + "/name"); file) std::getline(file, name);
  std::erase_if(name, [](char one) { return one < ' ' || one > '~'; });
  while (engine::Pen::wideOf(name) > NAME_WIDE) name.pop_back();
  return name.empty() ? "Version " + version : name;
}

/** None: it is called by its number again. */
void call(const std::string& folder, const std::string& version, const std::string& name) {
  const std::string path = folder + "/" + version + "/name";
  if (name.empty() || name == "Version " + version) { std::filesystem::remove(path); return; }
  write(path, name + "\n");
}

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
    std::vector<std::string> versions = versionsIn(wishes.folder);
    std::string version = versions.empty() ? "" : std::find(versions.begin(), versions.end(), wishes.version) != versions.end() ? wishes.version : newestOf(versions);
    std::vector<std::string> called;                 // what each of them is called
    const auto readNames = [&] { std::vector<std::string> now; for (const std::string& one : versions) now.push_back(calledIn(wishes.folder, one)); const bool other = now != called; called = std::move(now); return other; };
    readNames();
    const auto folderOf = [&](const std::string& one) { return one.empty() ? wishes.folder : wishes.folder + "/" + one; };
    auto model = std::make_unique<engine::Machine>(window, folderOf(version));
    std::unique_ptr<engine::Machine> next; std::string coming;       // another version, while it is being read
    std::size_t expected = engine::filesIn(folderOf(version), ".part").size();
    const auto pick = [&](const std::string& one) {
      coming = one; next.reset();
      if (one != version) next = std::make_unique<engine::Machine>(window, folderOf(one));
    };
    float asked = 0;
    const auto attempt = [&](const auto& change) {
      try { change(); }
      catch (const std::exception& problem) { window.title(title + " - " + problem.what()); std::fprintf(stderr, "%s\n", problem.what()); }
      readNames();
    };
    engine::Studio studio(window);
    engine::Orbit orbit;
    engine::Button rotate(window); rotate.on = wishes.rotate.value_or(false);
    engine::Pen pen(window);
    engine::Asking asking(window, pen);
    engine::Panel panel(window, pen); panel.folded = wishes.folded;
    engine::Switches switches(window, pen); switches.folded = wishes.shut;
    std::set<engine::Machine::Piece> hidden = wishes.hidden;          // also what another version has and this one does not
    std::vector<engine::Switches::Switch> pieces;
    const auto start = [&](float nearer = 1) { const engine::Box box = model->around(); orbit.start(wishes.at.value_or((box.low + box.high) * 0.5f), length(box.high - box.low) * 0.5f / nearer, wishes.yaw * DEGREE, wishes.pitch * DEGREE); };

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
        model->turn(bone, by);
        if (bone.ends_with(".L") && !all.contains(bone.substr(0, bone.size() - 1) + "R")) model->turn(bone.substr(0, bone.size() - 1) + "R", {by.x, -by.y, -by.z});      // the other of a pair does the same, mirrored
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
      for (const auto& [path, section] : model->sections()) for (const auto& one : section.joints) add(one);
      for (Turned& one : now) one.by = std::clamp(one.by, one.joint.least, one.joint.most);
      joints = std::move(now);
    };
    // All that something is made of, in the order its sections name them.
    const auto listPieces = [&] {
      std::vector<engine::Machine::Piece> order; std::set<engine::Machine::Piece> used;
      for (const auto& [path, section] : model->sections()) {
        for (const auto& one : section.pieces) if (std::find(order.begin(), order.end(), one) == order.end()) order.push_back(one);
        for (const auto& one : section.groups) used.insert(section.pieces[one.piece]);
      }
      pieces.clear();
      for (const auto& one : order) if (used.contains(one)) pieces.push_back({one[0], one[1], !hidden.contains(one)});
      model->hide(hidden);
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
      last = now;

      // While something is renamed, nothing else gets the mouse and the keys; nor what closed it.
      engine::Input input = window.input();
      if (asking.open()) {
        const engine::Asking::Answer named = asking.update(input, passed);
        if (named.name) attempt([&] { call(wishes.folder, asking.what(), *named.name); });
        if (named.away && versions.size() > 1) attempt([&] {
          const std::string gone = asking.what(), seen = next ? coming : version;
          throwAway(folderOf(gone));
          const auto at = std::find(versions.begin(), versions.end(), gone);
          const auto k = static_cast<std::size_t>(at - versions.begin());
          if (at != versions.end()) versions.erase(at);
          if (seen == gone || version == gone) pick(seen == gone ? versions[std::min(k, versions.size() - 1)] : seen);          // the one that takes its place in the list
          putInOrder(wishes.folder, versions);
        });
        view |= named.looks;
        input = {}; input.pointerX = input.pointerY = -1e6f;
      }

      // A newer version is shown at once, if it was the newest one that was looked at. What is shown stays until all of the other is there.
      if (there && !still && (asked += passed) > 0.5f) {
        asked = 0;
        if (std::vector<std::string> found = versionsIn(wishes.folder); found != versions) {
          const bool newest = versions.empty() || (next ? coming : version) == newestOf(versions);
          versions = std::move(found); view = true;
          if (!versions.empty() && (newest || std::find(versions.begin(), versions.end(), version) == versions.end())) pick(newestOf(versions));
        }
        view |= readNames();
      }
      if (next) {
        next->update(passed);
        const std::size_t all = engine::filesIn(folderOf(coming), ".part").size();
        if (!next->trouble().empty()) { window.title(title + " - version " + coming + ": " + next->trouble()); std::fprintf(stderr, "%s\n", next->trouble().c_str()); next.reset(); }
        else if (all && next->sections().size() >= all) {
          model = std::move(next); version = coming; expected = all; trouble.clear();
          numbers.clear(); fresh.clear();
          for (const auto& [path, section] : model->sections()) numbers[path] = static_cast<std::uint32_t>(section.mesh.number);
          listJoints(); listPieces(); turn(); view = true; window.title(title);
          std::printf("Version %s\n", version.c_str()); std::fflush(stdout);
        }
      }

      engine::Machine& machine = *model;
      if (machine.update(passed)) {
        for (const auto& [path, section] : machine.sections()) {
          const auto mesh = static_cast<std::uint32_t>(section.mesh.number);
          const auto known = numbers.find(path);
          if (known != numbers.end() && known->second == mesh) continue;
          numbers[path] = mesh;
          if (there) { fresh[path] = 1; window.title(title + " - new: " + nameOf(path)); std::printf("New: %s\n", nameOf(path).c_str()); std::fflush(stdout); }
        }
        if (there || machine.sections().size() >= expected) { listJoints(); listPieces(); }
        turn();
        if (!there && machine.sections().size() >= expected) { there = true; start(wishes.nearer); if (wishes.stand) orbit.stand(*wishes.stand); }
      }
      if (machine.trouble() != trouble) { trouble = machine.trouble(); if (!trouble.empty()) { window.title(title + " - " + trouble); std::fprintf(stderr, "%s\n", trouble.c_str()); if (!there) throw std::runtime_error(trouble); } }
      if (!there) { window.rest(0.01f); continue; }

      if (still) {
        engine::Texture done;
        const float shape = static_cast<float>(window.width()) / static_cast<float>(window.height());
        window.draw([&](engine::Frame& frame) { done = studio.draw(frame, machine, orbit.eye(shape), wishes.moment, true, {}); if (wishes.menus) { panel.draw(frame, done, sliders(), {"Versions", called, static_cast<std::size_t>(std::find(versions.begin(), versions.end(), version) - versions.begin())}); switches.draw(frame, done, pieces); } if (wishes.rotate) rotate.draw(frame, done); frame.show(done); });
        engine::writePng(wishes.picture, window.width(), window.height(), window.dots(done));
        return After::Closed;
      }

      if (!asking.open() && newer()) {
        const auto number = [](float one) { char text[32]; std::snprintf(text, sizeof text, "%.5f", static_cast<double>(one)); return std::string(text); };
        const std::array<float, 5> s = orbit.stand();
        words = {wishes.folder, "--stand", number(s[0]) + "," + number(s[1]) + "," + number(s[2]) + "," + number(s[3]) + "," + number(s[4]), "--rotate", rotate.on ? "on" : "off"};
        for (const auto& one : wishes.joints) { words.push_back("--joint"); words.push_back(one.bone + ":" + one.axis + ":" + number(one.least) + ":" + number(one.most)); }
        if (!version.empty() && version != newestOf(versions)) { words.push_back("--version"); words.push_back(version); }
        for (const std::string& one : panel.folded) { words.push_back("--fold"); words.push_back(one); }
        for (const std::string& one : switches.folded) { words.push_back("--shut"); words.push_back(one); }
        for (const auto& one : hidden) { words.push_back("--hide"); words.push_back(one[0] + "/" + one[1]); }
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
        float to = one.by + push * SPEED * seconds;
        if (one.joint.most - one.joint.least >= 360) to -= 360 * std::round(to / 360);       // all the way round, and on
        else to = std::clamp(to, one.joint.least, one.joint.most);
        if (push != 0 && to != one.by) { one.by = to; turn(); }
      }
      const std::vector<engine::Panel::Slider> slides = sliders();
      const auto listed = [&] {
        engine::Panel::List made{"Versions", called, 0};
        if (const auto at = std::find(versions.begin(), versions.end(), next ? coming : version); at != versions.end()) made.chosen = static_cast<std::size_t>(at - versions.begin());
        return made;
      };
      engine::Panel::List list = listed();
      const engine::Panel::Answer panelled = panel.update(input, slides, list, passed);
      if (panelled.picked) { pick(versions[*panelled.picked]); view = true; }
      if (panelled.meant) { asking.open(input, {versions[*panelled.meant], called[*panelled.meant], "version", NAME_WIDE, versions.size() > 1}); view = true; }
      if (panelled.from) {
        const std::string one = versions[*panelled.from];
        versions.erase(versions.begin() + static_cast<std::ptrdiff_t>(*panelled.from));
        versions.insert(versions.begin() + static_cast<std::ptrdiff_t>(panelled.to), one);
        attempt([&] { putInOrder(wishes.folder, versions); });
        view = true;
      }
      if (panelled.picked || panelled.from) list = listed();          // so that this frame has it already
      if (panelled.moved) turn();
      const engine::Switches::Answer switched = switches.update(input, pieces);
      if (switched.switched) {
        for (const auto& one : pieces) if (one.on) hidden.erase({one.group, one.name}); else hidden.insert({one.group, one.name});
        machine.hide(hidden); moved = true;       // its shadow changes too
      }
      view |= switched.looks;
      view |= panelled.looks;
      engine::Input rest = input;
      if (panel.under() || switches.under()) rest.wheel = 0;          // the wheel over a panel is not meant for the model
      view |= orbit.update(rest, window.width(), window.height(), seconds, [&](engine::Vec3 from, engine::Vec3 way) { return machine.hit(from, way); });
      view |= rotate.update(input);
      if (rotate.on && !input.turn) { orbit.round(ROUND * DEGREE * seconds); view = true; }      // held by hand, it waits
      for (auto one = fresh.begin(); one != fresh.end();) if ((one->second -= seconds / LIT) <= 0) { one = fresh.erase(one); view = true; if (fresh.empty()) window.title(title); } else ++one;

      // Only drawn if it looks different: the graphics card has nothing to do while one just looks.
      float rate = 0;
      for (const auto& [path, section] : machine.sections()) for (const engine::Machine::Screen& one : section.screens) rate = std::max(rate, one.rate);
      const long beat = static_cast<long>(moment * static_cast<double>(rate));
      if (!view && !moved && fresh.empty() && beat == tick && wide == window.width() && high == window.height()) {
        const double later = rate > 0 ? static_cast<double>(beat + 1) / static_cast<double>(rate) - moment : 0.1;
        window.rest(static_cast<float>(std::clamp(later, 0.001, asking.open() ? 0.03 : 0.1)));             // the mouse and keys end it at once
        continue;
      }
      tick = beat; wide = window.width(); high = window.height();
      const float shape = static_cast<float>(wide) / static_cast<float>(std::max(high, 1));
      const bool shadows = moved;
      bool drawn = false;
      window.draw([&](engine::Frame& frame) { const engine::Texture done = studio.draw(frame, machine, orbit.eye(shape), moment, shadows, fresh); panel.draw(frame, done, slides, list); switches.draw(frame, done, pieces); rotate.draw(frame, done); asking.draw(frame, done); frame.show(done); drawn = true; });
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
