#version 450
#extension GL_GOOGLE_include_directive : require
// Smooths what steps are left (FXAA): finds the ends of each step and slides along it.
#include "common.glsl"
layout(set = 2, binding = 0) uniform sampler2D from;
layout(set = 3, binding = 0) uniform Here { vec2 screen; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
float bright(vec2 p) { return textureLod(from, p, 0.0).a; }
void main() {
  vec2 one = 1.0 / screen; vec4 here = textureLod(from, at, 0.0); float m = here.a;
  float u = bright(at + vec2(0.0, one.y)), d = bright(at - vec2(0.0, one.y)), r = bright(at + vec2(one.x, 0.0)), l = bright(at - vec2(one.x, 0.0));
  float high = max(m, max(max(u, d), max(l, r))), low = min(m, min(min(u, d), min(l, r))), range = high - low;
  vec2 p = at;
  if (range > max(0.035, high * 0.11)) {
    float ur = bright(at + one), dl = bright(at - one), ul = bright(at + vec2(-one.x, one.y)), dr = bright(at + vec2(one.x, -one.y));
    float flat_ = abs(ul + ur - 2.0 * u) + 2.0 * abs(l + r - 2.0 * m) + abs(dl + dr - 2.0 * d);
    float up = abs(ul + dl - 2.0 * l) + 2.0 * abs(u + d - 2.0 * m) + abs(ur + dr - 2.0 * r);
    bool level = up >= flat_;                             // the edge runs from left to right
    float a = level ? d : l, b = level ? u : r, ga = abs(a - m), gb = abs(b - m), side = level ? one.y : one.x;
    if (ga >= gb) side = -side;
    float middle = 0.5 * ((ga >= gb ? a : b) + m), least = 0.25 * max(ga, gb);
    vec2 q = at + (level ? vec2(0.0, side) : vec2(side, 0.0)) * 0.5, along = level ? vec2(one.x, 0.0) : vec2(0.0, one.y), q1 = q, q2 = q;
    float e1 = 0.0, e2 = 0.0; bool end1 = false, end2 = false;
    for (int k = 0; k < 12; k++) {
      float far = k < 5 ? 1.0 : k < 9 ? 2.0 : 5.0;
      if (!end1) { q1 -= along * far; e1 = bright(q1) - middle; end1 = abs(e1) >= least; }
      if (!end2) { q2 += along * far; e2 = bright(q2) - middle; end2 = abs(e2) >= least; }
      if (end1 && end2) break;
    }
    float d1 = level ? at.x - q1.x : at.y - q1.y, d2 = level ? q2.x - at.x : q2.y - at.y;
    bool right = ((d1 < d2 ? e1 : e2) < 0.0) != (m < middle);
    float shift = right ? 0.5 - min(d1, d2) / (d1 + d2) : 0.0;
    float around = (2.0 * (u + d + l + r) + ul + ur + dl + dr) / 12.0, lone = smoothstep(0.0, 1.0, clamp(abs(around - m) / range, 0.0, 1.0));
    shift = max(shift, lone * lone * 0.75);               // single bright points too
    p += level ? vec2(0.0, side * shift) : vec2(side * shift, 0.0);
  }
  result = vec4(textureLod(from, p, 0.0).rgb + (hash(vec3(gl_FragCoord.xy, 7.0)) - 0.5) / 255.0, 1.0);
}
