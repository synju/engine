// How doors and windows open. Each comes in parts: part 0 stays in the wall, the others turn on their hinges or slide.
// A roll-up door rolls up instead, so its curtain is saved at a few heights: its parts 1 and up.
#pragma once

#include <array>
#include <string_view>

#include "sums.h"

namespace maker {

enum class What { Door, RollUp, Window, Opening };
constexpr const char* nameOf(What what) { return what == What::Door ? "Door" : what == What::RollUp ? "Roll-up door" : what == What::Window ? "Window" : "Opening"; }

constexpr Spot DOOR = {0.86, 2.04}, ROLLUP = {2.5, 2.15};                 // how wide and high: as in room.py and outside.py
constexpr std::array<Spot, 9> WINDOWS = {{{1.2, 1.1}, {1.5, 1.2}, {0.9, 0.7}, {1.0, 1.3}, {1.8, 1.0}, {0.7, 1.6}, {1.0, 0.8}, {0.8, 1.0}, {0.6, 0.45}}};
constexpr std::array<double, 4> LIFTS = {0.0, 0.35, 0.65, 0.97};         // how far up a roll-up door is saved

bool rolls(What what, int variant);
/** How many parts it is in, the frame included. */
int partsOf(What what, int variant);
/** The place of something, with one of its parts opened that much, 0 to 1. */
Place opened(const Place& where, What what, int variant, int part, double much);
/** Two moves after each other: a, and in that b. */
Place both(const Place& a, const Place& b);

}  // namespace maker
