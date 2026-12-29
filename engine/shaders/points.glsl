// The points of a cloud, see cloud.h: six corners for each. cloudFrom: where they are close to, and how far they are blue.
layout(set = 0, binding = 0) uniform sampler2DArray cloud;
const vec2 CORNERS[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(-1.0, 1.0), vec2(-1.0, 1.0), vec2(1.0, -1.0), vec2(1.0, 1.0));
vec3 pointOf(int which) { return texelFetch(cloud, ivec3(which % 256, which / 256 % 64, which / 16384), 0).xyz; }
// From orange over yellow, green and light blue to blue, as rainbow() in the drone's mapped.py
vec3 pointColour(vec3 at, vec4 from) {
  float hue = 0.5 + 3.5 * clamp(distance(at, from.xyz) / from.w, 0.0, 1.0);
  return clamp(abs(mod(vec3(hue) + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
}
