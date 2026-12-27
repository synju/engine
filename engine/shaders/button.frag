#version 450
// A round button: a box on a stand, with an arrow going round it. Orange when it is on.
layout(set = 3, binding = 0) uniform Here { float size, on, under, spare; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;

float line(vec2 p, vec2 a, vec2 b) { vec2 q = p - a, d = b - a; return length(q - d * clamp(dot(q, d) / dot(d, d), 0.0, 1.0)); }

void main() {
  const float WIDE = 0.055;
  vec2 p = at * 2.0 - 1.0;                         // -1 to 1, y down
  float dot_ = 2.0 / size, disc = clamp((0.98 - length(p)) / dot_ + 0.5, 0.0, 1.0);
  // The box, seen a little from above.
  vec2 b = p - vec2(0.0, -0.17);
  float d = min(line(b, vec2(0.0, -0.32), vec2(0.27, -0.17)), line(b, vec2(0.0, -0.32), vec2(-0.27, -0.17)));
  d = min(d, min(line(b, vec2(0.0, -0.02), vec2(0.27, -0.17)), line(b, vec2(0.0, -0.02), vec2(-0.27, -0.17))));
  d = min(d, min(line(b, vec2(0.27, -0.17), vec2(0.27, 0.15)), line(b, vec2(-0.27, -0.17), vec2(-0.27, 0.15))));
  d = min(d, min(line(b, vec2(0.0, -0.02), vec2(0.0, 0.30)), min(line(b, vec2(0.0, 0.30), vec2(0.27, 0.15)), line(b, vec2(0.0, 0.30), vec2(-0.27, 0.15)))));
  // The way it goes round: the front of a flat ring, open at the back, with a point at its right end.
  const vec2 R = vec2(0.60, 0.27), C = vec2(0.0, 0.20);
  float ring = 9.0;
  for (int k = 0; k < 24; k++) {
    float a = mix(-0.30, 3.60, float(k) / 24.0), c = mix(-0.30, 3.60, float(k + 1) / 24.0);
    ring = min(ring, line(p, C + R * vec2(cos(a), sin(a)), C + R * vec2(cos(c), sin(c))));
  }
  vec2 tip = C + R * vec2(cos(-0.30), sin(-0.30));
  ring = min(ring, min(line(p, tip, tip + vec2(-0.19, 0.05)), line(p, tip, tip + vec2(0.09, 0.18))));
  float drawn = clamp((WIDE - min(d, ring)) / dot_ + 0.5, 0.0, 1.0);
  vec3 ground = mix(mix(vec3(0.10, 0.105, 0.115), vec3(0.19, 0.20, 0.215), under), mix(vec3(0.85, 0.47, 0.13), vec3(0.94, 0.56, 0.20), under), on);
  vec3 lines = mix(vec3(0.86, 0.87, 0.88), vec3(0.07, 0.06, 0.05), on);
  float much = disc * mix(mix(0.78, 0.92, under), 1.0, max(on, drawn));
  result = vec4(mix(ground, lines, drawn) * much, much);
}
