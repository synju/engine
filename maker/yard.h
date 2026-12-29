// The things on the outer walls of the building and against them. plots.h does the rest of the plot.
#pragma once

#include "room.h"

namespace maker {

/** What a thing takes up along the wall: its own x may run the other way. */
Spot spanOn(const Face& face, double along, double low, double high);
bool freeOn(const Face& face, double a, double b, double low, double high, double gap = 0.06);

/** standing: on the ground, z is ignored. must: also without space. lift: how much higher than the ground, for what is sunk into it. */
struct Hung { std::optional<int> variant{}; bool standing = false, must = false; double lift = 0; };
/** Puts it there if there is space. */
bool hangOn(Room& room, Face& face, const std::string& name, double along, double z, const Hung& how = {});
/** The same, anywhere on these walls. */
bool somewhere(Room& room, const std::vector<Face*>& faces, const std::string& name, double low, double high, const Hung& how = {}, int tries = 30);
/** pipes: where the drainpipes are, by the number of the face and how far along. */
void dressWalls(Room& room, std::vector<Face>& faces, const std::vector<std::pair<std::size_t, double>>& pipes);

}  // namespace maker
