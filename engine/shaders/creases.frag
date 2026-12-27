#version 450
#extension GL_GOOGLE_include_directive : require
// Small dark places where things touch, from the depth picture. Half as large as that: for the first dot of every four.
#include "common.glsl"
#include "lens.glsl"
layout(set = 2, binding = 0) uniform sampler2D depth;
layout(set = 3, binding = 0) uniform Here { Lens lens; vec2 screen; float part; };                  // part: how far it looks around, of the usual 14 cm; 0 is all
layout(set = 3, binding = 1) uniform Moved { vec4 all, dark[16]; int many; };      // balls in place of what moves, and one around them all
layout(location = 0) out vec4 result;
vec3 spot(vec2 p) {                               // from the eye; the depth is that of the middle of a dot
  p = (floor(p * screen) + 0.5) / screen;
  return wayOf(lens, p) * lens.eye.w / max(textureLod(depth, p, 0.0).r, 1e-6);
}
void main() {
  vec2 at = (floor(gl_FragCoord.xy) * 2.0 + 0.5) / screen;
  float z = textureLod(depth, at, 0.0).r;
  if (z < 1e-6) { result = vec4(1.0); return; }
  vec2 one = 1.0 / screen;
  vec3 p = spot(at), xa = spot(at + vec2(one.x, 0.0)) - p, xb = p - spot(at - vec2(one.x, 0.0)),
       ya = spot(at - vec2(0.0, one.y)) - p, yb = p - spot(at + vec2(0.0, one.y));
  vec3 n = normalize(cross(dot(xa, xa) < dot(xb, xb) ? xa : xb, dot(ya, ya) < dot(yb, yb) ? ya : yb));
  float turn = hash(vec3(mod(gl_FragCoord.xy, 4.0), 3.0)) * 6.2832, dim = 0.0;
  float all_ = part > 0.0 ? part : 1.0, wide = min(0.13 * all_ / length(lens.up.xyz) / max(lens.eye.w / z, 0.05) * 0.5, 0.2);
  for (int k = 0; k < 16; k++) {
    float r = (float(k) + 0.6) / 16.0, a = float(k) * 2.4 + turn;
    vec3 v = spot(at + r * r * wide * vec2(cos(a) * screen.y / screen.x, sin(a))) - p;
    float d = length(v);
    dim += max(dot(v / max(d, 1e-5), n) - 0.12, 0.0) * clamp(1.0 - d / (0.14 * all_), 0.0, 1.0);
  }
  // Things that move are too small and thin for that: how much of what a place could see each of them takes away.
  float open = 1.0; vec3 to = all.xyz - lens.eye.xyz - p;
  if (many > 0 && length(to) < all.w + 0.4) for (int k = 0; k < many; k++) {
    to = dark[k].xyz - lens.eye.xyz - p; float d2 = dot(to, to), r2 = dark[k].w * dark[k].w;
    open *= 1.0 - 0.9 * max(dot(n, to) / sqrt(d2 + 1e-8), 0.0) * r2 / (r2 + d2);
  }
  result = vec4(vec3(clamp(1.0 - dim / 16.0 * 2.4, 0.0, 1.0) * open), 1.0);
}
