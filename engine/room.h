// A room that comes in while one is already in it: nearest and largest first, rough before fine.
#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "engine/camera.h"
#include "engine/platform.h"
#include "engine/stored_room.h"

namespace engine {

/** What is drawn from somewhere, and how finely: dot is how large a dot of the picture is one metre away; 0 for all there is.
 *  hides: other rooms only as far as they show through the holes in the walls. Not for an eye behind a mirror.
 *  close: nothing gets simpler within Room::whole(), however small it looks. For what someone looks through, not for shadows. */
struct Sight { Mat4 view; Vec3 at; float dot = 0; bool hides = false, close = false; };

/** How finely. coarse: how many times sooner shapes get simpler; sharpest: how wide a picture may be, 0 for as wide as it is;
 *  whole: how many times the size of the property everything keeps all of its shape. */
struct Fineness { float coarse = 1; int sharpest = 0; float whole = 1.5f; };

class Room {
public:
  /** Starts at once; shapes, pictures and light come in on other processor cores. For the folders see StoredRoom. */
  Room(Window& window, const std::string& folder, const std::string& textures, const Fineness& fineness = {});
  ~Room();

  const StoredRoom& about() const;
  /** How far away, in metres, things keep all of their shape for the one who looks. */
  float whole() const;
  /** Flat glass, for what it mirrors: all of it in one plane and close together. way, off: that plane; bend: how far parts of it turn from that, 0 if it is flat. The rest is only of those that are not. middle: of its
   *  area; curve: which way each place of it faces, had it one even bulge, three rows; sums: what that is worked out from, by area. */
  struct Pane { Vec3 way; float off = 0; Box box; float area = 0, bend = 0; Vec3 middle{}; std::array<std::array<float, 4>, 3> curve{}; std::array<double, 22> sums{}; };
  const std::vector<Pane>& panes() const;
  /** The place and direction to start from. */
  Camera start() const;
  /** Where one gets to when going from one spot to another: along walls, not through them. Walls count before they can be seen. */
  Vec3 go(Vec3 from, Vec3 to) const;

  /** What came in with the last update. */
  struct News {
    std::vector<std::size_t> pieces;              // which of them are finer now
    bool shapes = false, pictures = false;        // something is there for the first time
    bool light = false;                           // a layer of the soft light
    std::vector<StoredRoom::Sample> samples;
    /** Its light was made anew, see again: all of it is there now, and about() tells of it. */
    struct Relit { std::vector<std::uint8_t> shade, ground; };
    std::optional<Relit> relit;
  };
  /** Once a frame, before drawing: chooses what is needed from here, and takes in a little of what is ready. sight: of the picture. */
  const News& update(const Sight& sight);
  /** Its files have better light now, all else in them is as it was: takes that in while the old stays, until News::relit. */
  void again();
  /** Materials of things that are not part of the room: their pictures come in too. */
  void also(std::span<const int> materials);

  enum class Of { Solid, Dark };                  // Dark: without the glowing part of lamps
  /** Only shapes; the program and what it is told have been set. within: leaves out what does not touch it. */
  void shapes(Picture& picture, const Sight& sight, Of of, const Box* within = nullptr) const;
  /** Everything but glass, and glass, in the program for each surface. begin is called after each change of program, to
   *  tell it all but the material, which is block 2 and textures 6 to 9. */
  using Programs = std::array<Program, static_cast<std::size_t>(Surface::Count)>;
  void surfaces(Picture& picture, const Sight& sight, const Programs& programs, const std::function<void()>& begin) const;
  void glass(Picture& picture, const Sight& sight, const Programs& programs, const std::function<void()>& begin) const;
  /** Tells a program about a material, as surfaces does. */
  void material(Picture& picture, int which) const;

  /** Of a picture, or something plain in its place until it is there. */
  Read picture(int which, Reads how) const;
  Texture lightLayers() const;
  bool lightThere(int layer) const;

  struct State {
    bool rough, fine;                             // everything is there in some form; and as good as it can be seen from here
    std::size_t bytes;                            // on the graphics card
  };
  State state() const;

private:
  struct Inside;
  std::unique_ptr<Inside> inside;
};

/** Whether any of a box can be in the picture. */
bool within(const Box& box, const Mat4& view);

}  // namespace engine
