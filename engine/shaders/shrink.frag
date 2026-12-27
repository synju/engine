#version 450
#extension GL_GOOGLE_include_directive : require
// Half as large; first: only what is brighter than this, for the glow.
layout(set = 2, binding = 0) uniform sampler2D from;
layout(set = 3, binding = 0) uniform Here { vec2 screen; float first; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
void main() {
  vec2 o = 1.0 / screen; vec3 c = vec3(0.0);
  for (int x = 0; x < 2; x++) for (int y = 0; y < 2; y++) {
    vec3 s = texture(from, at + (vec2(x, y) - 0.5) * 2.0 * o).rgb;
    c += first > 0.0 ? max(s - first, 0.0) / (1.0 + max(s.r, max(s.g, s.b)) / (first * 12.0)) : s;
  }
  result = vec4(c / 4.0, 1.0);
}
