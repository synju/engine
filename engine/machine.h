// A thing of hard parts on joints: a droid, a crane, a door. It is stored in sections, each a file, and a section can be
// replaced while it is shown. How such a file is made: part.py in the asset library.
#pragma once

#include <array>
#include <functional>
#include <future>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/maths.h"
#include "engine/platform.h"

namespace engine {

class Machine {
public:
  /** What something is made of. All of its wear is worked out while it is drawn, see piece.frag. */
  enum class Kind : std::int32_t { Coat, Metal, Dark, Rubber, Plain, Glow, Shiny, Screen, Glass, Plastic };
  struct Matter { Kind kind = Kind::Plain; Vec3 tone, edge; float rough = 0.5f, wear = 0, seed = 0, glow = 0; bool brushed = false, broad = false; };
  /** Lights in rows, each a dot of a picture; its frames are below one another. */
  struct Screen { std::size_t matter = 0; int wide = 0, high = 0, frames = 1; float rate = 8; std::array<float, 2> at{}, size{}; std::vector<std::uint8_t> dots; Texture texture; };
  struct Group { int bone = 0; std::size_t matter = 0; std::uint32_t first = 0, many = 0; Box box; std::size_t piece = 0; bool hidden = false; };
  /** What a person calls something it is made of, under a heading. Two are the same if both words are. */
  using Piece = std::array<std::string, 2>;
  /** Something that can be moved by hand: round one axis of a bone, so many degrees at least and at most. With a name it also gets a
   *  slider, under the heading `group`. */
  struct Joint { std::string bone; char axis = 'z'; float least = 0, most = 0; std::string group, name; };
  struct Section {
    std::vector<Corner> corners; std::vector<std::uint32_t> triangles;
    std::vector<Matter> matters; std::vector<Group> groups; std::vector<Screen> screens; std::vector<Joint> joints; std::vector<Piece> pieces;
    Mesh mesh;
  };

  /** folder: where its sections are. Reads them in the background; until they are there, there is nothing. */
  Machine(Window& window, const std::string& folder);
  ~Machine();
  Machine(const Machine&) = delete;
  Machine& operator=(const Machine&) = delete;
  /** Takes in sections that were read, and looks for changed ones a few times a second. Whether anything is new. */
  bool update(float seconds);
  /** The same for good or bad: what went wrong last, empty if nothing did. */
  const std::string& trouble() const { return wrong; }

  const std::map<std::string, Section>& sections() const { return all; }
  /** Turns a bone round its own x, y and z, radians. What is geared to it spins along. A bone it does not have is left alone. */
  void turn(const std::string& bone, Vec3 by);
  /** Does not draw these, from now on, nor find them with hit(). All others are seen. */
  void hide(const std::set<Piece>& those);
  /** Where a bone is, as piece.vert wants it. For a cable `body` and `bend` hold the curve it is laid along, and the last of `side` is how long it is. */
  struct Place { Mat4 body, bend; std::array<float, 4> side{}; };
  const Place& place(int bone) const { return places.at(static_cast<std::size_t>(bone)); }
  Box around() const;
  /** How far it is from there, in lengths of `way`, if it is that way. */
  std::optional<float> hit(Vec3 from, Vec3 way) const;

private:
  struct Bone { std::string name; int parent = -1; Vec3 at, turned; int geared = -1; float times = 0; int end = -1; Vec3 a, b, bow, into{0, 0, 1}; float longness = 0; };          // the last ones only for a cable: from a on its parent to b on the bone `end`, going in along `into`
  struct Read { Section section; std::vector<Bone> bones; std::vector<std::string> parents, geared, ends; };       // bones by their own number in the file
  static Read read(const std::string& path);
  int bone(const std::string& name) const;
  void take(const std::string& path, Read read);
  void pose();
  Place laid(const Bone& cable) const;

  Window& window;
  const std::string folder;
  std::map<std::string, Section> all;
  std::map<std::string, std::int64_t> known;      // when each file was changed that is shown or being read
  std::map<std::string, std::future<Read>> coming;
  std::vector<Bone> bones; std::vector<Place> places;
  std::set<Piece> hidden;
  std::string wrong;
  float wait = 0;
};

}  // namespace engine
