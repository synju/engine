// Reads the rooms the asset library's room maker (live.py) writes, a piece at a time. Its files are described there and in detail.py.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "engine/image.h"
#include "engine/layouts.h"
#include "engine/maths.h"
#include "engine/platform.h"

namespace engine {

/** The numbers of a material as surface.frag is told them, in its order. */
struct Paint {
  Vec3 colour{0.5f, 0.5f, 0.5f}; float rough = 0.5f; Vec3 under{0.17f, 0.14f, 0.12f}; float metal = 0; Vec3 tint{1, 1, 1}; float through = 0;
  float bump = 0, grain = 300, glow = 0, coat = 0, wear = 0.5f, underMetal = 0.7f, saturation = 1, value = 1, shade = 1, dirt = 0, grime = 0, age = 0;
  float turnBy = 0, mown = 0; std::int32_t lamp = -1; float dyed = 0;       // dyed: a thing that moves is given the colour `under` instead of its own; 2: but not what is printed on it
  std::array<float, 2> keep{}, snap{}, many{}, from{};
  float rowsMany = 0, rowStep = 0, along = 0, more = 0;
};

struct Material {
  std::string name;
  std::uint32_t from = 0, corners = 0;            // of all its triangles in the file
  Surface surface = Surface::Plain;
  Paint paint;
  int picture = -1, way = -1, rough = -1;         // which of StoredRoom::pictures: its colours, its bumps, its roughness
  int rows = -1;                                  // which of StoredRoom::rowMaps
  bool repeated = false;
  bool shines() const { return paint.lamp >= 0 && paint.glow > 0; }       // the glowing part of a lamp: it does not stand in its own light
};

/** What the weather is made of. cover: how much of the sky is cloud; dark: how much darker those are; wet: the ground; share: how
 *  much light comes through, beside an overcast day; sun: what is left of it; fog: per metre at the ground; high: at this height
 *  a third is left, m; banks: how much of it drifts about in patches. */
struct Air { float cover = 0, dark = 0, rain = 0, wet = 0, fog = 0, high = 20, banks = 0, share = 1, sun = 1; };

constexpr std::size_t CHANNELS = 16;              // kinds of light in light.bin, at most: the sky, ways the sun shines, kinds of lamps

/** A time of day, all as light: red, green, blue. */
struct Time {
  std::string name;
  std::array<Vec3, CHANNELS> day{}, bulbs{};      // how much there is of each kind of light: from outside, and of lamps
  Vec3 sky, tint;                                 // the light under an open sky; how bright the picture of the world outside is
  bool sunny = false, lit = false, dark = false;  // the sun or the moon shines; lamps are on inside; and outside
  Vec3 sunWay{0, 0, -1}, sun;
  float soft = 0.01f, exposure = 0, outer = 1, looks = 0.16f;         // soft: how wide the sun is; outer: how many times lighter it really is outside
};

struct Lamp {
  std::string kind; int group = 0;                // group: which of the kinds of lamps in light.bin
  Vec3 at, axis, colour; float thick = 0;         // axis: half as long as it is
  Vec3 high, low;                                 // how much of it is seen along x, y, z, and against them
  Box reach;                                      // its light gets no further
};

/** A hole in a wall or the ceiling, with a door in it or not: from which zone to which, and the way through. */
struct Way { int from = 0, to = 0; Vec3 way; Box box; };

/** A room, a garage, a shed, and at last the yard. */
struct Zone { Box box; Vec3 eye; };

/** Which way a surface faces, as it is kept in a corner. */
void packedWay(const float* way, Corner& into);

class StoredRoom {
public:
  static constexpr int LEVELS = 4;                // 0 is all of it, then simpler and simpler

  struct Picture { std::string file; int widest; Keep keep; bool colour; };
  struct Part { int material; std::uint32_t from, corners; int dye = -1; bool printed = false; };             // of the triangles of a chunk
  /** Its triangles: first all that lets no light through, then what glows of lamps, then glass. */
  struct Chunk {
    std::vector<Corner> corners;
    std::vector<std::uint32_t> triangles;
    std::vector<Part> parts;
    std::uint32_t dark = 0, solid = 0;            // how many corners of triangles are the first, and the first two
    std::vector<std::uint32_t> numbers;           // if asked for: the number in the file of each corner
  };
  /** What light falls on a place, for knowing how light it is on the whole. zone: -1 for all rooms. */
  struct Sample { int zone; std::array<Vec3, CHANNELS> light; };
  struct Lawn { float tall = 0, side = 0; int wide = 0, high = 0, fine = 0, material = -1; };        // grass: where in cells of `side` metres, each fine by fine

  /** folder: that of the room; textures: that of the scanned pictures. Only reads what there is, which takes no time. */
  StoredRoom(const std::string& folder, const std::string& textures);

  /** A piece of the room at one level; of one that is placed only where its corners are, for the rest see its owner. Safe to call from several threads, each with its own File of `points`. */
  Chunk load(File& points, std::size_t piece, int level, bool numbered = false) const;
  /** All that is made of some material and those after it: what the room maker leaves whole. */
  Chunk loadFrom(std::size_t material) const;
  /** Light things that can be knocked about. They are not in the light of the room. */
  struct Loose { std::string name, kind; std::uint32_t points = 0, triangles = 0; std::vector<Part> parts; Vec3 at; std::array<float, 9> turn{}; float grams = 10; Vec3 half, axis; float start = 0, end = 0, high = 0; std::uint64_t from = 0; };       // kind: round, ball, flat or box
  Chunk loadLoose(std::size_t which) const;
  /** Bulbs and cables that can swing: the box they are in, and where they are fixed. */
  struct Hanging { Box box; Vec3 pivot; float grams = 100; };
  std::string lightFile() const { return folder + "/light.bin"; }
  std::uint64_t lightLayer(int layer) const;      // where it begins in there
  std::uint64_t corners() const { return many; }
  /** All dots of one layer of the soft light, four bytes each. */
  std::vector<std::uint8_t> light(int layer) const;
  /** Goes through the whole room and takes a sample here and there. */
  std::vector<Sample> samples() const;
  std::vector<std::uint8_t> shade() const;        // how much of the light of the windows reaches every flat surface, see panes.py
  std::vector<std::uint8_t> ground() const;       // how light it is on the ground outside between what stands there, 0 to 255
  std::vector<std::uint8_t> lawnPlaces() const;   // for each cell which light it gets, a float, and then for each fine cell whether grass grows
  /** Levels can be the same: this is the first one that is like it. */
  int same(std::size_t piece, int level) const { return first[piece][static_cast<std::size_t>(level)]; }

  std::string points;                             // the file with all the shapes
  std::vector<Material> materials;
  std::vector<Picture> pictures;
  std::vector<Box> pieces;                        // where each is
  /** The last of them have no shape of their own: each is an earlier one that stands elsewhere, perhaps in other colours. to: from there to here, three rows;
   *  lights: how much further its light is. The first is a piece as it is. */
  struct Placed { int like = -1; std::int32_t lights = 0; std::array<float, 12> to{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; std::uint32_t from = 0, many = 0; std::uint64_t number = 0; };      // its points in the file, and the number the first gets here: see place
  std::vector<Placed> placed;
  std::size_t owner(std::size_t piece) const { return piece < pieces.size() - placed.size() ? piece : static_cast<std::size_t>(placed[piece - (pieces.size() - placed.size())].like); }
  const Placed* placedAt(std::size_t piece) const { return piece < pieces.size() - placed.size() ? nullptr : &placed[piece - (pieces.size() - placed.size())]; }
  /** What a piece is made of at one level, without its shape: as in the chunk of its owner. */
  std::vector<Part> parts(std::size_t piece, int level) const;
  /** Points of the room by number: those in the file, and after those the ones of what is placed. Gives where it is in the file, and as what it is placed. */
  std::pair<std::uint64_t, const Placed*> point(std::uint64_t number) const;
  std::vector<int> zoneOf;                        // and in which room; `areas` for all that is outside, -1: in a wall, seen from both sides
  std::vector<Way> ways;
  std::array<float, LEVELS> apart{};              // points nearer together than this became one, metres
  std::vector<std::vector<float>> rowMaps;        // see layouts.h

  std::vector<Time> times;
  std::string condition;                          // the time of day it was made for
  int seed = 0;
  int lightWide = 1, lightRows = 1, lightLayers = 0, channels = 0, suns = 0;           // the first `channels` layers are what is drawn, after those what the windows give straight
  int shadeWide = 0, shadeHigh = 0;               // 0 for rooms made before there was a picture of their shadows
  std::vector<Lamp> lamps;
  std::vector<Loose> loose;
  std::vector<Hanging> hangs;
  std::vector<Zone> zones;
  static constexpr std::size_t VOIDS = 4;
  std::vector<std::array<float, 4>> voids;        // from x, y to x, y: what is not building though it lies within the box of a room, such as the notch of an L
  /** How far into such a place this is, m; less than nothing: outside of them all. */
  float inVoid(Vec3 p) const;
  /** Whether a place is in a zone, or this close to it. */
  bool isIn(std::size_t zone, Vec3 p, float more = 0) const { return holds(zones[zone].box, p, more) && (static_cast<int>(zone) >= areas || inVoid(p) <= more); }
  int areas = 1;                                  // so many of them are rooms
  Vec3 size;                                      // of the building, on the inside
  std::array<float, 4> plot{};                    // from x, y to x, y
  float top = 3;
  int groundWide = 1, groundHigh = 1; float groundSide = 1;
  Lawn lawn;
  float grassSize = 1;                            // of the picture of the lawn, m
  int around = -1, skyMask = -1;                  // of the pictures: the world outside, and where its sky is
  std::string aroundName;
  float heading = 0, dome = 30, below = 0; Vec3 middle;           // how that picture is laid around the plot

  std::vector<Box> solids;                        // walls, for not flying through them
  Vec3 reach;                                     // how far one can fly from the middle
  Vec3 left;                                      // where the room maker put what it left whole
  Vec3 eye, look;                                 // a good place to start, and what to look at

private:
  struct Row { int material; std::array<std::uint32_t, LEVELS> from, count; };          // triangles
  void sorted(Chunk& chunk) const;                 // solid things first, then what glows, then glass
  void gather(File& points, Chunk& chunk, bool numbered) const;
  std::vector<std::vector<Row>> rows;             // of each piece
  std::vector<std::array<int, LEVELS>> first;
  std::string folder;
  std::uint64_t many = 0;                         // points in the file
  int lightAll = 0;                               // layers in light.bin
};

}  // namespace engine
