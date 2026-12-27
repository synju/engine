#version 450
// The six sides of what a lamp sees, as one square: see bulbSees in surface.frag.
layout(set = 2, binding = 0) uniform samplerCubeArray from;
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
void main() {
  vec2 p = at * 2.0 - 1.0; vec3 d = vec3(p, 1.0 - abs(p.x) - abs(p.y));
  if (d.z < 0.0) d.xy = (1.0 - abs(d.yx)) * vec2(d.x >= 0.0 ? 1.0 : -1.0, d.y >= 0.0 ? 1.0 : -1.0);
  result = vec4(textureLod(from, vec4(normalize(d), 0.0), 0.0).r, 0.0, 0.0, 1.0);
}
