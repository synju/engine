#version 450
#extension GL_GOOGLE_include_directive : require
// Back to plain light, once the edges are smooth: see seen() in surface.frag.
layout(set = 2, binding = 0) uniform sampler2D from;
layout(set = 3, binding = 0) uniform Here { float squeeze; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
void main() { vec3 c = texture(from, at).rgb; result = vec4(c / max(1.0 - max(c.r, max(c.g, c.b)), 0.0005) / squeeze, 1.0); }
