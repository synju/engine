#version 450
#extension GL_GOOGLE_include_directive : require
// Beside how far things are: which way each flat piece faces.
#include "folded.glsl"
layout(set = 3, binding = 0) uniform Eye { vec4 eye; };
layout(location = 0) in vec3 at;
layout(location = 0) out vec4 result;
void main() {
  vec3 n = cross(dFdx(at), dFdy(at)); float size = length(n);
  n = size > 0.0 ? n / size : vec3(0.0, 0.0, 1.0);
  result = vec4(foldedOf(dot(n, eye.xyz - at) < 0.0 ? -n : n), 0.0, 0.0);
}
