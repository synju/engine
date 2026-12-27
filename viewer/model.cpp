// The window of the model viewer. All it shows and does is in the other half, model_show.cpp, which it swaps for a newer one while it
// is open: what it can be told is listed there.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <exception>
#include <string>
#include <vector>

#include "viewer/model_show.h"

namespace {

std::string library;
std::int64_t shown = 0, seen = 0;                 // when the one in use was made, and the one there now
std::chrono::steady_clock::time_point asked, since;
ShowModel* next = nullptr;

/** The other half as it is there now, if it goes with this window. */
ShowModel* load() {
  shown = seen = engine::changed(library);
  const auto* const made = static_cast<const Half*>(engine::partOf(library, "half"));
  if (!made) return nullptr;
  if (std::strcmp(made->platform, PLATFORM) != 0) { std::fprintf(stderr, "The newest viewer needs a new window: close it and open it again\n"); return nullptr; }
  return made->show;
}

/** Whether there is a newer one, looked at a few times a second. It has to be left alone for a moment first: it may still be being written. */
bool newer() {
  const auto now = std::chrono::steady_clock::now();
  if (now - asked < std::chrono::milliseconds(250)) return false;
  asked = now;
  if (const std::int64_t made = engine::changed(library); made != seen) { seen = made; since = now; return false; }
  if (seen == 0 || seen == shown || now - since < std::chrono::milliseconds(700)) return false;
  next = load();
  return next != nullptr;
}

}  // namespace

int main(int many, char** given) {
  try {
    std::vector<std::string> words(given + 1, given + many);
    int width = 1400, height = 1000; bool hidden = false;
    for (std::size_t k = 0; k + 1 < words.size(); k++) {
      if (words[k] == "--size" && std::sscanf(words[k + 1].c_str(), "%dx%d", &width, &height) != 2) throw std::runtime_error("--size can't be " + words[k + 1]);
      if (words[k] == "--picture") hidden = true;
    }
    library = engine::besides("libmodel_show.so");
    ShowModel* show = load();
    if (!show) throw std::runtime_error(library + " can't be used");
    engine::Window window("Model viewer", width, height, hidden);
    std::printf("Drawing with %s\n", window.graphics().c_str());
    ShowModel* before = nullptr;                  // the one that worked, in case the new one does not
    for (;;) {
      const After after = show(window, words, newer);
      if (after == After::Closed) return 0;
      if (after == After::Newer) { before = show; show = next; std::printf("A newer viewer, in the same window\n"); std::fflush(stdout); continue; }
      if (!before) return 1;
      show = before; before = nullptr;
    }
  } catch (const std::exception& problem) {
    std::fprintf(stderr, "%s\n", problem.what());
    return 1;
  }
}
