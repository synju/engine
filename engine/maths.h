// Places, directions and the matrices of a camera. Metres; z is up, as in the asset library.
#pragma once

#include <array>
#include <cmath>

namespace engine {

struct Vec3 { float x = 0, y = 0, z = 0; };

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3& operator+=(Vec3& a, Vec3 b) { return a = a + b; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }

inline Vec3 operator*(Vec3 a, Vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec3 unit(Vec3 a) { return a * (1 / length(a)); }

struct Box { Vec3 low, high; };
inline bool holds(const Box& box, Vec3 p, float more = 0) {
  return p.x > box.low.x - more && p.x < box.high.x + more && p.y > box.low.y - more && p.y < box.high.y + more && p.z > box.low.z - more && p.z < box.high.z + more;
}
inline bool meet(const Box& a, const Box& b) { return a.low.x <= b.high.x && b.low.x <= a.high.x && a.low.y <= b.high.y && b.low.y <= a.high.y && a.low.z <= b.high.z && b.low.z <= a.high.z; }

/** Column after column, as shaders want it. */
struct Mat4 { std::array<float, 16> m{}; };

inline Mat4 operator*(const Mat4& a, const Mat4& b) {
  Mat4 out;
  for (std::size_t c = 0; c < 4; c++) for (std::size_t r = 0; r < 4; r++) for (std::size_t k = 0; k < 4; k++) out.m[c * 4 + r] += a.m[k * 4 + r] * b.m[c * 4 + k];
  return out;
}

/** An eye: where it is, and one metre ahead of it how far half the picture reaches to the right and up. Nothing nearer is drawn. */
struct Eye { Vec3 at, ahead, right, up; float near = 0.03f; };

/** From the world to the picture. Depth is 1 at `near` in front of the eye and runs to 0 endlessly far away, which keeps
 *  it exact at every distance. */
inline Mat4 viewOf(const Eye& eye) {
  const Vec3 x = eye.right * (1 / dot(eye.right, eye.right)), y = eye.up * (1 / dot(eye.up, eye.up)), z = eye.ahead;
  Mat4 out;
  out.m = {x.x, y.x, 0, z.x, x.y, y.y, 0, z.y, x.z, y.z, 0, z.z, -dot(x, eye.at), -dot(y, eye.at), eye.near, -dot(z, eye.at)};
  return out;
}

}  // namespace engine
