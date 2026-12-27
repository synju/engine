#version 450
// How far a lamp sees in every way.
layout(set = 3, binding = 0) uniform Lamp { vec4 lamp; };
layout(location = 0) in vec3 at;
layout(location = 0) out vec4 result;
void main() { result = vec4(distance(at, lamp.xyz), 0.0, 0.0, 1.0); }
