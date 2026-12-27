// Makes rooms for an app that asks for them: a program of its own, so that it can be stopped halfway and its memory is all given back.
//
//     room_maker PARTS        PARTS: the asset library's folder with the ready made items
//
// Each line on stdin asks for a room: {"kind": "Workshop", "seed": 7, "folder": "..."}, and if wanted condition, size, clutter, layout, garden
// and upkeep, each a text or null; "rough": true tells once it can be opened in a rough light, before it is done. Each line on stdout that begins with @ is JSON: {"ready": true} once, then what maker.h says of MakerTold.
// The asset library's live.py takes and gives the same.
#include <simdjson.h>

#include <array>
#include <cstdio>
#include <iostream>
#include <optional>
#include <string>

#include "maker.h"

namespace {

void say(const char* message, void*) { std::printf("@%s\n", message); std::fflush(stdout); }

void failed(const std::string& why) {
  std::string safe;
  for (const char one : why) {
    if (one == '"' || one == '\\') safe += '\\';
    safe += static_cast<unsigned char>(one) < ' ' ? ' ' : one;
  }
  say(("{\"failed\": \"" + safe + "\"}").c_str(), nullptr);
}

/** What a line says under this name, as text; nothing for null or when it is not there. */
std::optional<std::string> asked(simdjson::dom::element line, const char* name) {
  std::string_view text;
  std::int64_t number = 0;
  if (!line[name].get(text)) return std::string(text);
  if (!line[name].get(number)) return std::to_string(number);
  return {};
}

}  // namespace

int main(int many, char** given) {
  if (many != 2) { std::fputs("room_maker PARTS\n", stderr); return 2; }
  Maker* maker = maker_new(given[1]);
  if (!maker) { failed(maker_problem()); return 1; }
  say("{\"ready\": true}", nullptr);
  simdjson::dom::parser parser;
  for (std::string text; std::getline(std::cin, text);) {
    if (text.empty()) continue;
    simdjson::dom::element line;
    if (parser.parse(text).get(line)) { failed("this is no JSON"); continue; }
    constexpr std::array<const char*, 9> NAMES = {"folder", "kind", "seed", "condition", "size", "clutter", "layout", "garden", "upkeep"};
    std::array<std::optional<std::string>, 9> words;
    std::array<const char*, 9> w{};
    for (std::size_t n = 0; n < NAMES.size(); n++) { words[n] = asked(line, NAMES[n]); w[n] = words[n] ? words[n]->c_str() : nullptr; }
    if (!w[0] || !w[1] || !w[2]) { failed("a room needs a folder, a kind and a seed"); continue; }
    bool rough = false;
    if (line["rough"].get(rough)) rough = false;
    maker_build(maker, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], rough, say, nullptr);       // it says itself when it fails
  }
  maker_free(maker);
}
