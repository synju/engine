#include "engine/camera.h"

#include <algorithm>

namespace engine {

namespace {

constexpr float MOUSE = 0.003f;                   // radians for each step of the mouse
constexpr float STICK = 2.4f;                     // radians a second with the stick all the way

/** A stick rests a little off its middle, and small pushes should do little. */
void ease(float& x, float& y) {
  const float far = std::sqrt(x * x + y * y), used = std::clamp((far - 0.14f) / 0.84f, 0.0f, 1.0f);
  const float scale = far > 0 ? used * (0.45f + 0.55f * used * used) / far : 0;
  x *= scale; y *= scale;
}

float pulled(float trigger) { return std::max(trigger - 0.04f, 0.0f) / 0.96f; }

}  // namespace

Vec3 Camera::ahead() const { return {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)}; }
Vec3 Camera::right() const { return {std::sin(yaw), -std::cos(yaw), 0}; }

float Camera::tall(float shape) const { return std::min(1.0588f / shape, 0.75f); }

Eye Camera::eye(float shape) const {
  const float half = tall(shape);
  return {at, ahead(), right() * (half * shape), Vec3{-std::cos(yaw) * std::sin(pitch), -std::sin(yaw) * std::sin(pitch), std::cos(pitch)} * half};
}

void FreeFlight::update(Camera& camera, const Input& input, float seconds) {
  Vec3 wish;
  bool hurry = input.boost;
  if (input.look) {
    const auto held = [&](Key key) { return input.held(key) ? 1.0f : 0.0f; };
    wish = {held(Key::D) - held(Key::A), held(Key::W) - held(Key::S), std::max(held(Key::Space), held(Key::E)) - std::max(held(Key::Control), held(Key::Q))};
    hurry = hurry || input.held(Key::Shift);
    float& pace = hurry ? fast : usual;
    pace = std::clamp(pace * std::exp(input.wheel * 0.12f), 0.2f, 15.0f);
    turnRight += input.mouseRight; turnDown += input.mouseDown;
  }
  float flyRight = input.leftRight, flyAhead = input.leftUp, lookRight = input.rightRight, lookUp = input.rightUp;
  ease(flyRight, flyAhead); ease(lookRight, lookUp);
  wish = wish + Vec3{flyRight, flyAhead, pulled(input.rightTrigger) - pulled(input.leftTrigger)};
  if (const float far = length(wish); far > 1) wish = wish * (1 / far);
  wish = wish * (hurry ? fast : usual);
  speed = speed + (wish - speed) * (1 - std::exp(-seconds * 11));

  // The mouse reports in lots, not one per frame: each frame takes a part, so the view turns evenly.
  const float part = std::abs(turnRight) + std::abs(turnDown) < 0.2f ? 1 : 1 - std::exp(-seconds * 60);
  camera.yaw -= turnRight * part * MOUSE + lookRight * STICK * seconds;
  camera.pitch = std::clamp(camera.pitch - turnDown * part * MOUSE + lookUp * STICK * seconds, -1.5f, 1.5f);
  turnRight *= 1 - part; turnDown *= 1 - part;

  camera.at = camera.at + (camera.right() * speed.x + camera.ahead() * speed.y + Vec3{0, 0, speed.z}) * seconds;
}

}  // namespace engine
