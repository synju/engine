#include "engine/orbit.h"

#include <algorithm>
#include <cmath>

namespace engine {

namespace {
constexpr float MOUSE = 0.006f;                   // radians for each step of the mouse
constexpr float STEP = 0.16f;                     // how much nearer each step of the wheel goes
constexpr float NEAREST = 0.02f;                  // metres
}  // namespace

Vec3 Orbit::ahead() const { return {std::cos(yaw_) * std::cos(pitch_), std::sin(yaw_) * std::cos(pitch_), std::sin(pitch_)}; }
Vec3 Orbit::right() const { return {std::sin(yaw_), -std::cos(yaw_), 0}; }
Vec3 Orbit::up() const { return cross(right(), ahead()); }

Eye Orbit::eye(float shape) const { return {at, ahead(), right() * (HALF * shape), up() * HALF, 0.005f}; }

void Orbit::start(Vec3 middle_, float radius, float yaw, float pitch) {
  middle = around = middle_;
  yaw_ = yaw; pitch_ = pitch; wheel = 0;
  at = middle - ahead() * (radius / HALF * 0.98f);
}

void Orbit::round(float by) {
  const float c = std::cos(by), s = std::sin(by);
  const auto turned = [&](Vec3 p) { const Vec3 q = p - middle; return Vec3{middle.x + q.x * c - q.y * s, middle.y + q.x * s + q.y * c, p.z}; };
  at = turned(at); around = turned(around);
  yaw_ = std::remainder(yaw_ + by, 2 * 3.14159265f);
}

/** The point under the pointer; beside the thing it is as far as its middle. */
Vec3 Orbit::under(const Input& input, int width, int height, const Look& look) const {
  const float w = static_cast<float>(std::max(width, 1)), h = static_cast<float>(std::max(height, 1));
  const Vec3 way = ahead() + right() * (HALF * w / h * (2 * input.pointerX / w - 1)) + up() * (HALF * (1 - 2 * input.pointerY / h));
  const std::optional<float> far = look(at, way);
  return at + way * (far ? *far : std::max(dot(middle - at, ahead()), 0.05f));
}

bool Orbit::update(const Input& input, int width, int height, float seconds, const Look& look) {
  bool changed = false;
  if (input.turn && !turning) around = under(input, width, height, look);
  turning = input.turn;
  if (turning && (input.mouseRight != 0 || input.mouseDown != 0)) {
    changed = true;
    const Vec3 to = at - around;
    if (input.held(Key::Shift)) {                 // what was under the pointer stays under it
      const float each = 2 * HALF * std::max(dot(around - at, ahead()), 0.03f) / static_cast<float>(std::max(height, 1));
      at = at - right() * (input.mouseRight * each) + up() * (input.mouseDown * each);
    } else {
      const float x = dot(to, right()), y = dot(to, up()), z = dot(to, ahead());
      yaw_ -= input.mouseRight * MOUSE;
      pitch_ = std::clamp(pitch_ - input.mouseDown * MOUSE, -1.55f, 1.55f);
      at = around + right() * x + up() * y + ahead() * z;
    }
  }
  if (input.wheel != 0) { around = turning ? around : under(input, width, height, look); wheel += input.wheel; }
  if (std::abs(wheel) > 0.002f) {                 // a part of it each frame, so it glides
    const float now = std::abs(wheel) < 0.02f ? wheel : wheel * (1 - std::exp(-seconds * 18));
    wheel -= now;
    const Vec3 to = at - around;
    const float far = length(to), next = std::clamp(far * std::exp(-STEP * now), NEAREST, 20.0f);
    if (far > 1e-4f) at = around + to * (next / far);
    changed = true;
  } else wheel = 0;
  return changed;
}

}  // namespace engine
