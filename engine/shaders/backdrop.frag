#version 450
#extension GL_GOOGLE_include_directive : require
// Behind what stands in the studio: plain grey, lighter in the middle.
#include "common.glsl"
layout(set = 3, binding = 0) uniform Here { float shape, squeeze; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
void main() {
  vec2 p = (at - vec2(0.5, 0.42)) * vec2(min(shape, 1.8), 1.0);
  vec3 c = mix(vec3(0.150, 0.155, 0.165), vec3(0.030, 0.031, 0.034), smoothstep(0.0, 1.05, length(p)));
  c *= 1.0 + (hash(vec3(gl_FragCoord.xy, 3.0)) - 0.5) * 0.02;                     // no steps in it
  result = vec4(c * squeeze / (1.0 + c.b * squeeze), 1.0);
}
