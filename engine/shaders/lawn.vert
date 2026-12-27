#version 450
#extension GL_GOOGLE_include_directive : require
// Short grass: blades in squares around the camera, thinner further away until only the picture on the ground is left.
#define SCENE set = 1, binding = 0
#include "scene.glsl"
#define NOISE set = 0, binding = 1
#define FLAT_NOISE
#include "common.glsl"
layout(set = 0, binding = 0) uniform sampler2D lightMap;
layout(set = 0, binding = 2) uniform sampler2D lawnMap;       // where it grows
layout(set = 0, binding = 3) uniform sampler2D whoseMap;      // the light of the ground there, see lawn_of in live.py
layout(set = 0, binding = 4) uniform sampler2D diffMap;
// lawnReach: from how far to how far there are fewer and fewer blades; squares: two in each, chosen in lawn.cpp
layout(std140, set = 1, binding = 1) uniform Lawn { vec4 lawnBox, lawnReach; vec2 lawnSize; float lawnTall, lawnWide, lawnThick, lawnMany; vec4 squares[240]; };
layout(location = 0) out vec3 vPlace;
layout(location = 1) centroid out vec3 vNormal;
layout(location = 2) centroid out vec3 vLight;
layout(location = 4) out vec2 vUv;
layout(location = 5) centroid out float vEdge;
layout(location = 6) centroid out float vOut;
layout(location = 7) centroid out vec3 vGrass;
vec3 lightOf(ivec2 at) {
  int one = int(texelFetch(whoseMap, clamp(at, ivec2(0), textureSize(whoseMap, 0) - 1), 0).r + 0.5), wide = textureSize(lightMap, 0).x; ivec2 there = ivec2(one % wide, one / wide);
  return texelFetch(lightMap, there, 0).rgb * skyOut + texelFetch(lightMap, there + ivec2(0, lightRows), 0).rgb * lampOut;
}
void main() {
  int which = gl_VertexIndex / 5, part_ = gl_VertexIndex % 5; vec2 pair = squares[gl_InstanceIndex / 2].xy; if (gl_InstanceIndex % 2 == 1) pair = squares[gl_InstanceIndex / 2].zw;
  vec2 square = pair, position = part_ == 0 ? vec2(-1.0, 0.0) : part_ == 1 ? vec2(1.0, 0.0) : part_ == 2 ? vec2(-0.8, 0.5) : part_ == 3 ? vec2(0.8, 0.5) : vec2(0.0, 1.0);
  vec4 blade = vec4(hash(vec3(which, 1.0, 4.0)), hash(vec3(which, 2.0, 4.0)), (float(which) + 0.5) / lawnMany, fract(float(which) * 0.6180340));    // its place in the square, which one, how it is turned
  gl_Position = vec4(0.0, 0.0, 9.0, 1.0); vOut = 1.0; vEdge = 0.0; vPlace = vNormal = vLight = vGrass = vec3(0.0); vUv = vec2(0.0);
  vec3 dice = vec3(hash(vec3(square, 1.0)), hash(vec3(square, 2.0)), hash(vec3(square, 3.0)));
  vec2 root = (square + fract(blade.xy + dice.xy)) * lawnWide, part = (root - lawnBox.xy) * lawnBox.zw;
  float far = distance(vec3(root, 0.0), eye), left = smoothstep(lawnReach.x, lawnReach.y, far) * (1.0 - smoothstep(lawnReach.z, lawnReach.w, far));
  if (blade.z > left || textureLod(lawnMap, part, 0.0).r < 0.5) return;
  vec4 tone = lawnTone(root);
  float own = hash(vec3(blade.w * 97.0, square)), rare = hash(vec3(blade.w * 53.0, square.yx)), up = position.y;
  if (rare > 0.7 + tone.w) return;                       // thin in places
  float turn = 6.2832 * fract(blade.w + dice.z), dry = step(0.88, fract(rare * 17.0));
  float tall = lawnTall * (0.35 + 0.95 * own * own) * (0.55 + 0.75 * tone.w) * mix(0.3, 1.0, smoothstep(0.0, 0.25, left - blade.z)), lean = tall * (0.15 + 1.1 * fract(own * 7.0)) * up * up;
  vec2 way = vec2(cos(turn), sin(turn)), side = vec2(-way.y, way.x);
  float wide = (0.0014 + 0.0018 * fract(own * 13.0)) * lawnThick * (1.0 + 0.12 * far);
  vPlace = vec3(root + way * lean + side * position.x * wide, -0.013 + tall * up * (1.0 - 0.3 * up * fract(own * 7.0)));
  vNormal = normalize(vec3(-way * 0.35 + side * position.x * 0.3, 1.0));
  vec2 at = (root - lawnBox.xy) / lawnSize.x - 0.5; ivec2 low = ivec2(floor(at)); vec2 f = fract(at);
  vLight = mix(mix(lightOf(low), lightOf(low + ivec2(1, 0)), f.x), mix(lightOf(low + ivec2(0, 1)), lightOf(low + ivec2(1, 1)), f.x), f.y);
  vGrass = textureLod(diffMap, root / lawnSize.y, 6.0).rgb * (0.45 + 0.95 * up) * (0.7 + 0.6 * fract(own * 29.0)) * mix(mix(vec3(0.85, 1.0, 0.8), vec3(1.15, 1.0, 0.9), fract(own * 41.0)), vec3(2.1, 1.35, 1.7), dry); vUv = vec2(own, up);
  gl_Position = view * vec4(vPlace, 1.0);
}
