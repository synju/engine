// Fire, smoke, sparks and dust: effects made for Effekseer (.efkefc), drawn in the light of the room. Effekseer works out where all
// of it is; how it is drawn is in here and in shaders/effect.*.
//
// What an effect can use: sprites, rings, ribbons, tracks and models, with all their settings, also bending what is behind them.
// Not: materials made in its editor (load says so) and particles that live on the graphics card.
#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/maths.h"
#include "engine/platform.h"

namespace engine {

class Effects {
public:
  explicit Effects(Window& window);
  ~Effects();
  Effects(const Effects&) = delete;
  Effects& operator=(const Effects&) = delete;

  /** Its number, for play; the same file is only read once. Throws std::runtime_error with the reason if it can't be used. */
  int load(const std::string& path);

  struct How {
    Vec3 at; float turned = 0, size = 1;          // turned: radians, round the upright
    float shines = 1;                             // how much light its white gives, in the measure of the room's light
    std::optional<Vec3> lit{};                    // the light that falls on what does not shine itself, on smoke; nothing: what is usual where one looks. See Around::smoke
  };
  /** Starts one. Gives its number, for the next few; they do nothing once it is over. */
  int play(int effect, const How& how);
  void change(int one, const How& how);
  /** It makes nothing new, and what is there ends as it would have. */
  void end(int one);
  void stop(int one);                             // gone at once
  bool plays(int one) const;
  bool any() const;                               // whether there is anything to see

  /** What light one gives, as it was last drawn: added up from all in it that shines. */
  struct Gives { int one; Vec3 at; float wide; Vec3 light; };     // at: its middle; wide: how far about that it lies, m; light: candela, in the measure of the room's light
  const std::vector<Gives>& gives() const;

  void update(float seconds);

  /** Over the picture `on`, which is that of the eye. far: how far everything in it is; spare: as large, and gets something else. usual: see How::lit. */
  void draw(Frame& frame, const Eye& eye, Texture on, Texture far, Texture spare, float usual);

private:
  struct Inside;
  std::unique_ptr<Inside> inside;
};

}  // namespace engine
