#version 450
#extension GL_GOOGLE_include_directive : require
// Dots that hang in the room. Those just behind a surface show too: what was measured is a little off.
#include "points.glsl"
// eye: and by how much they are in front; size: of a dot 1 m away and at least, both of half the picture, across and up
layout(set = 1, binding = 0) uniform Cloud { mat4 view; vec4 cloudFrom, eye, size; };
layout(location = 0) out vec2 at;
layout(location = 1) out vec3 colour;
void main() {
  vec3 place = pointOf(gl_VertexIndex / 6), to = eye.xyz - place; float far = max(length(to), 1e-4);
  at = CORNERS[gl_VertexIndex % 6]; colour = pointColour(place, cloudFrom);
  vec4 seen = view * vec4(place, 1.0), near = view * vec4(place + to / far * min(eye.w * (1.0 + 0.1 * far), far * 0.5), 1.0);
  gl_Position = seen.w > 0.02 ? vec4(seen.xy / seen.w + at * max(size.xy / far, size.zw), clamp(near.z / near.w, 0.0, 1.0), 1.0) : vec4(0.0, 0.0, 2.0, 1.0);
}
