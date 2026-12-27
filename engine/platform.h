// The one place that talks to the system: window, mouse, keys, controller, files and graphics card. Another
// platform means another platform.cpp; the rest of the engine only sees what is in here.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace engine {

struct Colour { float r, g, b; };                 // as shown on the screen, 0 to 1

/** Keys by where they are on the keyboard, named as on an English one. */
enum class Key {
  W, A, S, D, Q, E, Space, Shift, Control, F, T, R, Up, Down, Left, Right,
  B, C, G, H, I, J, K, L, M, N, O, P, U, V, X, Y, Z, Zero, One, Two, Three, Four, Five, Six, Seven, Eight, Nine,
  Escape, Enter, Tab, Back, Delete, Home, End, PageUp, PageDown, Plus, Minus, Alt, Count
};

/** What the person does, as of this frame. */
struct Input {
  std::array<bool, static_cast<std::size_t>(Key::Count)> keys{}, fresh{};
  bool held(Key key) const { return keys[static_cast<std::size_t>(key)]; }
  bool pressed(Key key) const { return fresh[static_cast<std::size_t>(key)]; }        // went down in this frame

  bool look = false;                              // the right mouse button is held: the pointer stays put and the mouse looks around
  bool turn = false;                              // the same with the middle one
  bool grab = false, press = false;               // the left one is held; it went down in this frame
  float pointerX = 0, pointerY = 0;               // where the pointer is, in dots of the window from its left top
  float mouseRight = 0, mouseDown = 0, wheel = 0; // since the last frame; wheel: away from the person is more

  // The controller; all 0 without one. Sticks -1 to 1, right and up are more; triggers 0 to 1.
  float leftRight = 0, leftUp = 0, rightRight = 0, rightUp = 0, leftTrigger = 0, rightTrigger = 0;
  bool boost = false;                             // A
};

/** A file to read from, any part of it at any time. Throws std::runtime_error with the reason if that can't be done. */
class File {
public:
  explicit File(const std::string& path);
  ~File();
  File(const File&) = delete;
  File& operator=(const File&) = delete;

  std::uint64_t size() const;
  void read(std::uint64_t from, void* into, std::size_t bytes);
  std::vector<std::uint8_t> all();
  /** All of it as if it were in memory, for reading a little here and there. Good for as long as the file is open. */
  std::span<const std::uint8_t> open();

private:
  std::string name;
  void* stream;
  std::span<const std::uint8_t> laid;
};

/** When a file was last changed, a number that only ever tells that it did; 0 if it is not there. */
std::int64_t changed(const std::string& path);
/** The files in a folder whose names end like this, in order; none if there is no such folder. */
std::vector<std::string> filesIn(const std::string& folder, const std::string& ending);

/** A file that lies next to the program that runs. */
std::string besides(const std::string& name);
/** Something in a library of ours, by its name; nothing if it is not there or the library can't be used. It works with a copy, so the
 *  file can be replaced and used again, and what was found before stays good. */
void* partOf(const std::string& library, const char* name);

/** Sound that is made on the spot. Throws std::runtime_error if nothing can be heard here. */
class Sounding {
public:
  static constexpr int RATE = 48000;              // a second
  /** make: fills so many pairs of left and right, -1 to 1. It is called from a thread of its own. */
  explicit Sounding(std::function<void(float* pairs, int many)> make);
  ~Sounding();
  Sounding(const Sounding&) = delete;
  Sounding& operator=(const Sounding&) = delete;
  void on(bool on_);                              // it starts silent

private:
  struct Inside;
  std::unique_ptr<Inside> inside;
};

/** A corner of a triangle, as the graphics card gets it. */
struct Corner {
  float x, y, z;
  std::int16_t wayX, wayY;                        // which way the surface faces, see packedWay in stored_room.cpp
  float u, v;                                     // the place in its picture
  std::uint32_t more;                             // which light is this point's (24 bits), is it outside (1), how near an edge (7)
  std::uint16_t shadeX = 0, shadeY = 0;           // the place in the picture of window shadows, 0 to 65535: see panes.py
};

/** What the graphics card keeps for us. All of it lives as long as the window, unless it is dropped. */
struct Program { std::size_t number = 0; };
struct Mesh { std::size_t number = 0; };
struct Texture { std::size_t number = 0; };

/** What a dot of a texture holds. */
enum class Dots {
  Screen,                                         // red, green, blue, alpha, a byte each, as on a screen
  Plain,                                          // the same, but just numbers
  Window,                                         // the same with blue first, as windows want it: then a picture is only copied into one
  Pair, One,                                      // two bytes, one byte
  PressedScreen, PressedPlain, PressedPair, PressedOne,          // the same in blocks of 4 by 4, see press.h. They can only be read
  Light, Way, Far, Number, Numbers,               // four halves, two halves, one half, one float, four floats
  Depth                                           // how near: 1 right in front, 0 endlessly far
};
enum class Form { Flat, Layers, Cubes, Solid };   // Cubes: any number of them, six layers each. Solid: layers is how deep it is

struct TextureLook {
  int width = 1, height = 1;
  Dots dots = Dots::Screen;
  Form form = Form::Flat;
  int layers = 1, levels = 1;                     // levels: with its smaller copies; 0 is all of them
  bool drawn = false;                             // something is drawn in it
  int samples = 1;                                // looks for each dot, for smooth edges; such a one can't be read, only resolved
};

/** How a texture is read: repeated or not beyond its sides, Round: only sideways; Exact: no mixing of dots. */
enum class Reads { Repeated, Once, Round, Exact };
struct Read { Texture texture; Reads how = Reads::Once; };

/** How a program draws. */
struct Drawn {
  enum class Corners { Strip, Triangles, Mesh } corners = Corners::Strip;      // Strip, Triangles: it makes up its own corners
  enum class Over { Replace, Tint, Add, Cover } over = Over::Replace;          // Tint: what is there is multiplied by it; Cover: it goes over it, as much as its alpha says
  enum class Hidden { Never, Drawn, Kept } hidden = Hidden::Never;             // behind other things; Kept: hides nothing itself
  bool colour = true, depth = false;              // what it draws in
  Dots dots = Dots::Light;
  bool blind = false;                             // there is a colour, but it is left alone
  int samples = 1, layers = 1;                    // layers: how many it draws in at once, see Place
  int cornerTextures = 0, colourTextures = 0, cornerValues = 1, colourValues = 1;
};

/** Things being drawn in one place. */
class Picture {
public:
  virtual ~Picture() = default;
  virtual void use(Program program) = 0;
  virtual void forCorners(std::uint32_t block, const void* values, std::size_t size) = 0;      // what the program's first half is told
  virtual void forColours(std::uint32_t block, const void* values, std::size_t size) = 0;      // and its second half
  virtual void cornerTextures(std::uint32_t first, std::span<const Read> textures) = 0;
  virtual void colourTextures(std::uint32_t first, std::span<const Read> textures) = 0;
  virtual void use(Mesh mesh) = 0;
  virtual void draw(std::uint32_t corners) = 0;   // that it makes up itself
  virtual void draw(std::uint32_t from, std::uint32_t corners, std::uint32_t times = 1) = 0;   // part of the mesh in use
};

/** Where to draw. */
struct Place {
  std::optional<Texture> colour{}, depth{}, resolved{};           // resolved: gets the smooth picture of a colour with several samples
  int layer = 0, level = 0;                       // of the colour
  int layers = 1;                                 // how many of them at once, up to 4: the program gives a colour for each
  std::optional<std::array<float, 4>> clear{};    // the colour is first filled with this
  bool clearDepth = false, keepDepth = false;
  std::array<int, 4> area{};                      // left, top, width, height; nothing: all of it
};

/** A frame while it is being drawn. */
class Frame {
public:
  virtual ~Frame() = default;
  virtual void draw(const Place& place, const std::function<void(Picture&)>& paint) = 0;
  virtual void smaller(Texture texture) = 0;      // makes its smaller copies anew
  /** Fills its first rows with this right away, for what is drawn from here on. */
  virtual void fill(Texture texture, const void* dots, std::size_t bytes, int rows) = 0;
  /** Puts a whole flat picture in one layer of another that is as large. */
  virtual void copy(Texture from, Texture to, int layer) = 0;
  virtual void show(Texture texture) = 0;         // on the window
};

/** A window and the graphics card that draws in it. Throws std::runtime_error with the reason if something can't be had. */
class Window {
public:
  /** hidden: there is no window, not even a screen is needed; what is drawn can only be saved. */
  Window(const std::string& title, int width, int height, bool hidden = false);
  ~Window();
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  /** Takes in what happened since the last frame. False once it was asked to close. */
  bool update();
  const Input& input() const;
  void fullScreen(bool on);
  void title(const std::string& words);
  /** Does nothing until something happens, or for so long at most. */
  void rest(float seconds);
  bool fullScreen() const;

  int width() const;                              // in dots
  int height() const;
  float dense() const;                            // dots for each step the system measures in: more on a fine screen
  void size(int width, int height);               // of a hidden one, from the next frame on

  /** Both halves as SPIR-V. */
  Program program(std::span<const std::uint32_t> corners, std::span<const std::uint32_t> colours, const Drawn& how);
  /** Both are copied to the graphics card with the next frame. Triangles: three numbers of corners each. */
  Mesh mesh(std::span<const Corner> corners, std::span<const std::uint32_t> triangles);
  Texture texture(const TextureLook& look);
  /** Fills a layer of it (all of a solid one) with the next frame. smaller: then makes the smaller copies. */
  void fill(Texture texture, const void* dots, std::size_t bytes, int layer = 0, int level = 0, bool smaller = false);
  void drop(Texture texture);
  void drop(Mesh mesh);
  TextureLook about(Texture texture) const;       // what it was made as
  bool pressed() const;                           // whether the graphics card can read pressed ones

  /** Draws a frame. Waits for the screen, so it never draws more frames than can be seen. A hidden one waits until it is
   *  drawn, but not with ahead: then call ask and answer, or the graphics card gets more work than it can do. */
  void draw(const std::function<void(Frame&)>& paint, bool ahead = false);
  /** What a texture of Dots::Plain or Dots::Window holds now, four bytes a dot, red first, the top row first. */
  std::vector<std::uint8_t> dots(Texture texture);
  void dots(Texture texture, std::vector<std::uint8_t>& into);           // the same, without new memory each time
  /** The same without waiting: ask for it, draw on, and get the answer later, the oldest first. asked: how many are still to come. */
  void ask(Texture texture);
  int asked() const;
  bool answer(std::vector<std::uint8_t>& into);     // as the texture holds it; true if it had to be waited for, so that it was done just now

  /** Which way it talks to the graphics card, such as "vulkan", and the card's name. */
  std::string graphics() const;
  std::size_t memory() const;                      // bytes on the graphics card, of all shapes and pictures

private:
  struct Inside;
  std::unique_ptr<Inside> inside;
};

}  // namespace engine
