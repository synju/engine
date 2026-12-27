#version 450
// A piece of a machine: it is hard, so it only turns and moves. But a cable is bent: it is stored straight,
// along z, and laid along two curves, from a to the middle and from there to b.
layout(set = 1, binding = 0) uniform Place { mat4 view, body, bend; vec4 side; };         // side: its w is how long a cable is, 0 for what is hard
// For a cable: body holds a, its way there, the middle, its way there; bend holds b and its way there.
layout(location = 0) in vec3 position;
layout(location = 1) in vec2 folded;
layout(location = 2) in vec2 edges;
layout(location = 3) in uint corner;
layout(location = 0) out vec3 own;                // from the middle of its bone
layout(location = 1) out vec3 at;
layout(location = 2) centroid out vec3 way;
layout(location = 3) centroid out vec3 use;       // on a wide edge, on a sharp one, in a corner
layout(location = 4) flat out mat3 turned;
#extension GL_GOOGLE_include_directive : require
#include "folded.glsl"
invariant gl_Position;
void main() {
  mat4 place = body; vec3 local = position;
  if (side.w > 0.0) {
    float t = clamp(position.z / side.w, 0.0, 1.0) * 2.0;
    bool late = t > 1.0; if (late) t -= 1.0;
    vec3 a = late ? body[2].xyz : body[0].xyz, u = late ? body[3].xyz : body[1].xyz, b = late ? bend[0].xyz : body[2].xyz, v = late ? bend[1].xyz : body[3].xyz;
    vec3 c = 3.0 * (b - a) - 2.0 * u - v, d = 2.0 * (a - b) + u + v;
    vec3 along = normalize(u + t * (2.0 * c + t * 3.0 * d)), one = normalize(side.xyz - along * dot(side.xyz, along));
    place = mat4(vec4(one, 0.0), vec4(cross(along, one), 0.0), vec4(along, 0.0), vec4(a + t * (u + t * (c + t * d)), 1.0));
    local.z = 0.0;
  }
  own = position; turned = mat3(place); at = (place * vec4(local, 1.0)).xyz; way = mat3(place) * unfolded(folded); use = vec3(edges, float(corner & 255u) / 255.0);
  gl_Position = view * vec4(at, 1.0);
}
