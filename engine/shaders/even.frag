#version 450
#extension GL_GOOGLE_include_directive : require
// Takes the grain out of the dark corners, but not across edges. They were worked out half as large.
#include "lens.glsl"
layout(set = 2, binding = 0) uniform sampler2D from;
layout(set = 2, binding = 1) uniform sampler2D depth;
layout(set = 3, binding = 0) uniform Here { Lens lens; vec2 screen; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
float far(vec2 p) { return lens.eye.w / max(textureLod(depth, p, 0.0).r, 1e-6); }
void main() {
  float here = far(at), sum = 0.0, all = 0.0; ivec2 low = ivec2(floor(gl_FragCoord.xy * 0.5 - 0.25)), most = textureSize(from, 0) - 1;
  for (int x = -1; x < 3; x++) for (int y = -1; y < 3; y++) {
    ivec2 one = clamp(low + ivec2(x, y), ivec2(0), most); float w = max(0.0, 1.0 - abs(far((vec2(one * 2) + 0.5) / screen) - here) / (0.02 * here + 0.005)) + 1e-4;
    sum += texelFetch(from, one, 0).r * w; all += w;
  }
  result = vec4(vec3(sum / all), 1.0);
}
