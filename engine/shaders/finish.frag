#version 450
#extension GL_GOOGLE_include_directive : require
// The glow and the final colours: Blender's AgX with the Medium High Contrast look.
#include "common.glsl"
layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D glowA;
layout(set = 2, binding = 2) uniform sampler2D glowB;
layout(set = 2, binding = 3) uniform sampler2D glowC;
layout(set = 3, binding = 0) uniform Here { float exposure; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
vec3 agx(vec3 c) {
  c = mat3(0.842479062253094, 0.0423282422610123, 0.0423756549057051, 0.0784335999999992, 0.878468636469772, 0.0784336,
           0.0792237451477643, 0.0791661274605434, 0.879142973793104) * c;
  c = clamp((log2(max(c, 1e-10)) + 12.47393) / 16.5, 0.0, 1.0);
  vec3 x2 = c * c, x4 = x2 * x2;
  c = 15.5 * x4 * x2 - 40.14 * x4 * c + 31.96 * x4 - 6.868 * x2 * c + 0.4298 * x2 + 0.1191 * c - 0.00232;
  float y = lum(c);
  c = pow(max(c, 0.0), vec3(1.2)) * 1.04; y = lum(c);
  c = y + (c - y) * 1.1;
  c = mat3(1.19687900512017, -0.0528968517574562, -0.0529716355144438, -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
           -0.0990297440797205, -0.0989611768448433, 1.15107367264116) * c;
  c = clamp(c, 0.0, 1.0);                                 // measured against Blender's own pictures
  return mix(0.46 * pow(c / 0.46, vec3(1.35)), 1.0 - 0.54 * pow((1.0 - c) / 0.54, vec3(1.15)), step(0.46, c));
}
void main() {
  vec3 c = texture(picture, at).rgb;
  c += (texture(glowA, at).rgb + texture(glowB, at).rgb + texture(glowC, at).rgb) * 0.035;
  c = agx(c * exposure);
  result = vec4(c, sqrt(lum(c * c)));                 // and how bright it looks, for SMOOTH
}
