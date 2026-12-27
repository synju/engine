// Renames or deletes something: a small menu at the pointer, which opens a dialog to type the name in, or to be sure about deleting it.
#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "engine/pen.h"
#include "engine/platform.h"

namespace engine {

class Asking {
public:
  struct Answer { bool looks = false; std::optional<std::string> name; bool away = false; };          // it looks different; OK was pressed, with this in the field; it is to be deleted

  Asking(Window& window_, Pen& pen_) : window(window_), pen(pen_) {}

  struct About { std::string what, name, kind; float most = 0; bool deletes = true; };          // what: whatever the caller knows it by; kind: such as "version"; most: how wide the name can be, before dense(); whether it can be deleted
  /** Opens the menu where the pointer is. */
  void open(const Input& input, const About& one);
  bool open() const { return now != Now::Shut; }        // then nothing else should get the mouse and the keys
  const std::string& what() const { return about.what; }

  Answer update(const Input& input, float seconds);
  void draw(Frame& frame, Texture on);

private:
  enum class Now { Shut, Menu, Rename, Delete };
  enum class On { Nothing, Rename, Delete, Field, Cancel, Good };
  struct Place { float x, y, w, h; };
  Place place(On on) const;
  Place dialog() const;
  On under(const Input& input) const;
  bool type(const Input& input, float seconds);

  Window& window;
  Pen& pen;
  Now now = Now::Shut;
  On over = On::Nothing;
  About about;
  std::string name;
  float left = 0, top = 0;                        // where the menu is
  std::size_t caret = 0;                          // before which letter
  bool all = false;                               // all of the name is selected
  float blink = 0, holding = 0;                   // for how long the caret has stood still, and a key has been held
};

}  // namespace engine
