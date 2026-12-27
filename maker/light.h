// The soft light of a room for every time of day at once, by glow.c: the sky, every way the sun shines and each kind of lamp are kept apart.
// What has sharp shadows is left to the viewer: the sun, and the lamps that are live. As glow.py.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "light_c.h"
#include "panes.h"
#include "times.h"

namespace maker {

/** Something that shines: where, how large, how much from six sides (+x, -x, +y and so on), its colour, how far it reaches. */
struct LampAt {
  std::string kind;
  Triple at{}, low{}, high{}, axis{};
  std::array<double, 6> seen{};
  Triple colour{}, from{}, to{};
  double thick = 0;
  bool live = false;                              // the viewer draws its light itself
  std::vector<std::array<double, 9>> spots;       // places on it its light is said to come from: where, which way, how much
};

class Light {
public:
  static constexpr int WIDE = 1024;               // sites in a row of the picture that holds the light
  static constexpr double SIDE = 0.03;            // metres: side of the squares in ground
  static constexpr std::size_t PANES = 5, CHANNELS = PANES + GROUPS;       // what comes from outside: the sky and every way the sun shines; then the lamps
  /** Nothing is lit yet, see light. scene, charts: have to stay as they are. near: what is lit first, the part of the building one is in. */
  Light(const Scene& scene, const Room& room, const Materials& materials, const std::vector<Triple>& back, const Charts& charts, const Box& near);
  /** How far it is: a rough light, and only a hint of it away from near; the real light near, but for how sharp the shadows of windows are; the real
   *  light everywhere. All is in the same place in each. Near and Hint can be left out. */
  enum class Step { Hint, Near, All };
  void light(Step step);

  /** What a camera there looks at, a small picture of it: for each spot a site, or less than 0. */
  std::vector<std::int32_t> sees(const Flat3& eye, const Flat3& look) const;
  /** How much of each channel makes this time of day in the rooms: what comes from outside, without the sun itself, and what the lamps give, on or not. */
  using Mix = std::array<Triple, CHANNELS>;
  std::pair<Mix, Mix> mix(const TimeOfDay& time) const;
  /** What a photographer would choose: dark walls do not make a dark picture, but a night still looks like one. */
  double exposure(const TimeOfDay& time, const std::vector<std::int32_t>& seen) const;
  /** The light as the viewer wants it, a picture for each layer with 4 bytes for each site. */
  std::vector<unsigned char> packed() const;

  std::vector<LampAt> lamps;
  std::vector<unsigned char> ground, shade;       // how open the ground is; how much of the light of windows reaches flat things
  int across = 0, along = 0, rows = 0;            // squares of the ground; rows of a layer
  static constexpr int LAYERS = static_cast<int>(CHANNELS + GROUPS - 1 + PANES);
private:
  GlowRoom about() const;
  const Scene& scene;
  const Charts& charts;
  struct Freed { void operator()(Glow* one) const { glow_free(one); } };
  std::unique_ptr<Glow, Freed> glow;
  std::vector<char> close;                        // of each site: whether it is near
  std::vector<float> field, boxNear, boxFar;      // of ground; the flat surfaces of charts, near and not
  std::vector<float> clear, back, gate, sun, spot, shed, door;
  std::vector<int> lampRows;
  std::vector<unsigned char> out, flat;
  std::vector<float> direct, soft, pane;          // for each site, colour, channel
};

}  // namespace maker
