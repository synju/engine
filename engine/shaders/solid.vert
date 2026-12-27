#version 450
#extension GL_GOOGLE_include_directive : require
// Only where things are: for depth and shadows.
layout(set = 1, binding = 0) uniform Place { mat4 view; };
#include "swayed.glsl"
#include "placed.glsl"
layout(location = 0) in vec3 position;
layout(location = 0) out vec3 at;
invariant gl_Position;
void main() { vec3 way = vec3(0.0); at = swayed(placed(position), way); gl_Position = view * vec4(at, 1.0); }
