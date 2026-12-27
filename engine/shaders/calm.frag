#version 450
#extension GL_GOOGLE_include_directive : require
// Takes the grain out of what shadows.frag made: each dot with those around it that lie in the same plane.
#include "lens.glsl"
#include "folded.glsl"
layout(set = 3, binding = 0) uniform Here { Lens lens; vec2 screen; float rough; int sheets; };       // sheets: how many of the four are in use. rough: of a picture with only every fourth dot
layout(set = 2, binding = 0) uniform sampler2DArray from;
layout(set = 2, binding = 1) uniform sampler2D depth;
layout(set = 2, binding = 2) uniform sampler2D facing;
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result[4];
float same(ivec2 next, vec3 n, float level, float z, int step_) {        // how far that place is off this plane, beside how far away it is
  if (any(lessThan(next, ivec2(0))) || any(greaterThanEqual(next, ivec2(screen) / step_))) return 0.0;
  next *= step_; float d = texelFetch(depth, next, 0).r;
  return max(1.0 - abs(dot(n, wayOf(lens, (vec2(next) + 0.5) / screen)) / max(d, 1e-6) - level) * z * 400.0, 0.0);
}
vec4 evened(int sheet, ivec2 one, vec4 near, vec4 corner) {
  vec4 sum = texelFetch(from, ivec3(one, sheet), 0) * 4.0 + texelFetch(from, ivec3(one + ivec2(1, 0), sheet), 0) * near.x + texelFetch(from, ivec3(one - ivec2(1, 0), sheet), 0) * near.y
    + texelFetch(from, ivec3(one + ivec2(0, 1), sheet), 0) * near.z + texelFetch(from, ivec3(one - ivec2(0, 1), sheet), 0) * near.w;
  if (rough > 0.5) sum += texelFetch(from, ivec3(one + ivec2(1, 1), sheet), 0) * corner.x + texelFetch(from, ivec3(one - ivec2(1, 1), sheet), 0) * corner.y
    + texelFetch(from, ivec3(one + ivec2(1, -1), sheet), 0) * corner.z + texelFetch(from, ivec3(one + ivec2(-1, 1), sheet), 0) * corner.w;
  return sum;
}
void main() {
  int step_ = rough > 0.5 ? 2 : 1; ivec2 one = ivec2(gl_FragCoord.xy); float z = texelFetch(depth, one * step_, 0).r;
  for (int k = 0; k < 4; k++) result[k] = vec4(1.0);
  if (z < 1e-6) return;
  vec3 way = wayOf(lens, (vec2(one * step_) + 0.5) / screen), n = unfolded(texelFetch(facing, one * step_, 0).rg); float level = dot(n, way) / z;
  // How much each dot around counts. Unrolled, as lists that are read by number are slow.
  vec4 near = vec4(0.0), corner = vec4(0.0);
  near = vec4(same(one + ivec2(1, 0), n, level, z, step_), same(one - ivec2(1, 0), n, level, z, step_), same(one + ivec2(0, 1), n, level, z, step_), same(one - ivec2(0, 1), n, level, z, step_)) * 2.0;
  if (rough > 0.5) corner = vec4(same(one + ivec2(1, 1), n, level, z, step_), same(one - ivec2(1, 1), n, level, z, step_), same(one + ivec2(1, -1), n, level, z, step_), same(one + ivec2(-1, 1), n, level, z, step_));
  float all = 4.0 + dot(near, vec4(1.0)) + dot(corner, vec4(1.0));
  result[0] = evened(0, one, near, corner) / all;
  if (sheets > 1) result[1] = evened(1, one, near, corner) / all;
  if (sheets > 2) result[2] = evened(2, one, near, corner) / all;
  if (sheets > 3) result[3] = evened(3, one, near, corner) / all;
}
