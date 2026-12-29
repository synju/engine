// What can be touched: the shapes of a room, coming in nearest first, and things that move among them. The work is done by Jolt.
// Everything here is as small as a paper cup and as light as a leaf, so its limits are set for that.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/maths.h"
#include "engine/stored_room.h"

namespace engine {

/** A turning, row by row: from the thing to the room. */
using Turn = std::array<float, 9>;
inline Vec3 outOf(const Turn& r, Vec3 v) { return {r[0] * v.x + r[1] * v.y + r[2] * v.z, r[3] * v.x + r[4] * v.y + r[5] * v.z, r[6] * v.x + r[7] * v.y + r[8] * v.z}; }
inline Vec3 into(const Turn& r, Vec3 v) { return {r[0] * v.x + r[3] * v.y + r[6] * v.z, r[1] * v.x + r[4] * v.y + r[7] * v.z, r[2] * v.x + r[5] * v.y + r[8] * v.z}; }

/** What a moving thing feels like from outside, around its middle. */
struct Feel {
  struct Ball { Vec3 at; float radius; };
  std::vector<Ball> balls;                        // these, or else one of:
  Vec3 half;                                      // a box
  Vec3 axis; float start = 0, end = 0, high = 0;  // something round along an axis, how wide at both ends
  float kg = 0.01f; Vec3 turns;                   // how heavy, and how hard to turn around each of its own axes, kg m2
  float grip = 0.4f, spring = 0.25f;
  float rolls = 0;                                // how fast rolling dies out, per second
};

struct Moving { Vec3 at, speed, spin; Turn turn{1, 0, 0, 0, 1, 0, 0, 0, 1}; bool awake = false; };     // spin: as in the room, radians a second

/** Two things touching during the last step. */
struct Touching { int one, other; int ball; Vec3 at, way; float into, along; };      // other: -1 for the room. way: out of the other. into, along: how fast they came together and slid, m/s

class Solid {
public:
  /** Starts at once, on other processor cores. */
  explicit Solid(const StoredRoom& room);
  ~Solid();

  /** What is near there comes in first. */
  void want(Vec3 at);
  /** Whether everything within reach of a place is there. */
  bool ready(Vec3 at, float reach) const;

  /** What a straight line meets of the room, in way * limit at most. point: a corner of what was met, by its number in the room's file. */
  struct Met { float far; std::uint32_t point; };
  std::optional<Met> ray(Vec3 from, Vec3 way, float limit) const;
  /** The same of everything, what moves too, but one thing: how far until there is something, `limit` for nothing. */
  float reach(Vec3 from, Vec3 way, float limit, int without) const;
  float free(Vec3 from, Vec3 way, float limit) const { const auto met = ray(from, way, limit); return met ? met->far : limit; }

  int add(const Feel& form, Vec3 at, const Turn& turn);
  Moving where(int thing) const;
  void put(int thing, const Moving& now);
  /** For the next step only. twist: as in the room. A sleeping thing stays asleep. */
  void push(int thing, Vec3 force, Vec3 twist);
  /** At once, at some place. */
  void knock(int thing, Vec3 at, Vec3 press);
  void wake(int thing);                           // and keep it awake for a while
  void step(float seconds);
  const std::vector<Touching>& touching() const;

private:
  struct Inside;
  std::unique_ptr<Inside> inside;
};

}  // namespace engine
