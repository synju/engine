// The time of day, the weather, lamps that flicker or fade, and eyes that get used to it: how much of every kind of light
// there is now, and how bright the picture is made. Only numbers; look.cpp draws with them.
#pragma once

#include <optional>
#include <random>
#include <string>
#include <vector>

#include "engine/stored_room.h"

namespace engine {

enum class Weather { Clear, Clouds, LightDrizzle, Drizzle, LightRain, Rain, HeavyRain, InsaneRain, Fog, Banks };
enum class Lamps { Steady, Flicker, Dim, Fade, Dark, Storm, Told };             // Dark: none, and hardly light outside; Storm: the same, with lightning

/** All light as of this frame. */
struct LightNow {
  std::array<Vec3, CHANNELS> day{}, bulbs{};      // of each layer of the soft light
  Vec3 skyOut{1, 1, 1}, tint;                     // how much more there is outside than in the soft light; the picture of the world outside
  float lampOut = 1, beamOut = 1, outer = 1, glow = 1;  // beamOut: the same for what is carried along, which is on by day too         // glow: of small things that shine, which do not dazzle in the dark
  float usualLight = 1, usualOut = 1;             // what most of the rooms gets, and what most of the yard gets
  bool sunOn = false; Vec3 sunWay{0, 0, -1}, sunColour; float sunSoft = 0.01f;
  Air air;
  float exposure = 1;
  bool turning = false;                           // one time of day is fading into another
};

constexpr float BRIGHT = 140;                     // cd/m2 of something white in one unit of light

class Daylight {
public:
  /** Starts at the room's own time of day, in clear weather. */
  explicit Daylight(const StoredRoom& room);

  /** What time of day it is to be, by its name; one fades into the other. Throws std::runtime_error if the room has no such time. */
  void turnTo(const std::string& time, Weather weather);
  const std::string& time() const { return wished; }
  Weather weather() const { return sky; }
  /** evening: with lamps that flicker, fade or are dim it is evening outside, whatever the time of day says. */
  void lamps(Lamps kind, bool evening = false);
  /** Something else works out how the light changes. How much there is now of what comes from outside and of the lamps, and of lightning, as a part of the first. */
  void told(float day, float lamp, float lightning) { kind = Lamps::Told; dayPart = day; lampPart = lamp; flash = lightning; }

  /** Once they are there: how light it is on the whole. Until then that is a guess. */
  void take(std::vector<StoredRoom::Sample> samples_);

  /** The room tells other times of day now, in a light that was made anew: fades to that. */
  void anew();

  /** A moment further. eye: where one looks from; eyes get used to the light there. */
  void update(float seconds, Vec3 eye);
  const LightNow& now() const { return light; }
  /** What lights that something carries give back, about, in lux: eyes get used to it. */
  void besides(float lux) { extra = lux; }
  /** The same of fires. */
  void burning(float lux) { fires = lux; }
  /** For a camera, which sees it as it really is: nothing is evened out as eyes do. */
  void plainly(bool on) { plain = on; }
  /** How many lux fall on things in one of the zones, without such lights. */
  float lux(int zone_) const;
  /** Which of the zones a place is in; -1: in a wall. */
  int zoneAt(Vec3 place) const;
  int within() const { return zone; }

private:
  /** A time of day in some weather, with what most places then get: from outside and of lamps. */
  struct Moment : Time {
    Vec3 ratio{1, 1, 1}; float lampOut = 1, night = 1, bright = 0; Air air;      // bright: and that much more of the sun, where it shines
    std::vector<std::array<float, 2>> usual;      // the rooms, and then each zone of its own
  };
  struct Parts { float day = 1, sun = 1, lamp = 1; };

  void fadeTo(Moment next);
  Moment momentOf(const std::string& name, Weather weather) const;
  void measure(Moment& moment) const;
  void weathered(Moment& moment, Weather weather) const;
  Moment frozen() const;
  static Moment between(const Moment& a, const Moment& b, float part);
  Parts parts() const;
  std::array<float, 3> usualAt(int at, float outer) const;
  float wellLit() const;
  float outerNow() const;
  void stepLamps(float seconds);
  void stepEyes(float seconds);
  void tell();

  const StoredRoom& room;
  std::vector<StoredRoom::Sample> samples;
  Moment moment;
  std::optional<Moment> from, to; float part = 0; Moment after; float stopsAfter = 0;    // while it fades
  std::string wished; Weather sky = Weather::Clear;
  int zone = 0; bool entered = false;
  float extra = 0, fires = 0; bool plain = false;
  float out = 0, stops = 0, dazzle = 0;                       // how much one is outside, 0 to 1; how much brighter eyes make it, in halvings
  Lamps kind = Lamps::Steady;
  float beamShare = -1;                           // how much weaker the light outside is drawn than it is
  float dayPart = 1, lampPart = 1, flash = 0, left = 0, peak = 0, turned = 0, period = 10, low = 0; int strokes = 0;
  std::mt19937 dice;
  LightNow light;
};

}  // namespace engine
