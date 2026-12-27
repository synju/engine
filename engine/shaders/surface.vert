#version 450
#extension GL_GOOGLE_include_directive : require
#define SCENE set = 1, binding = 0
#include "scene.glsl"
#include "swayed.glsl"
#include "placed.glsl"
layout(set = 0, binding = 0) uniform sampler2D lightMap;      // see light.frag
layout(location = 0) in vec3 stored;
layout(location = 1) in vec2 folded;
layout(location = 2) in vec2 uv;
layout(location = 3) in uint more;
layout(location = 4) in vec2 inShade;
layout(location = 0) out vec3 vPlace;
layout(location = 1) centroid out vec3 vNormal;
layout(location = 2) centroid out vec3 vLight;
layout(location = 4) out vec2 vUv;
layout(location = 5) centroid out float vEdge;
layout(location = 6) centroid out float vOut;
layout(location = 8) centroid out vec3 vPane;
layout(location = 9) centroid out vec2 vShade;
invariant gl_Position;
// Daylight in a room comes in low and gets less towards the ceiling: more so than the stored light says, as that is evened out.
float higher(vec3 p) { return mix(1.0, 0.45, smoothstep(0.3, 1.0, p.z / max(roomHigh[0].z, 0.1)) * (1.0 - vOut)); }
void main() {
  vec3 position = placed(stored);
  int one = int(more & 0xffffffu) + lightsOn, wide = textureSize(lightMap, 0).x; ivec2 there = ivec2(one % wide, one / wide);
  // Part of a doorway to outside: from the light of the room to that of the yard across the wall, by where it is and which way it
  // faces. Never by where one looks from: then it changes in one step.
  float within_ = 1.0;
  vec3 way = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));            // see packedWay in stored_room.cpp
  if (way.z < 0.0) way.xy = (1.0 - abs(way.yx)) * vec2(way.x < 0.0 ? -1.0 : 1.0, way.y < 0.0 ? -1.0 : 1.0);
  way = turned(way);
  vPlace = swayed(position, way); vNormal = normalize(way); vUv = uv;
  float outward = 0.0;
  for (int k = 0; k < roomAreas; k++) {
    vec3 a = roomLow[k].xyz - position, b = position - roomHigh[k].xyz, d = max(a, b); float off = max(d.x, d.y);
    if (off < within_) { within_ = off; outward = d.x > d.y ? (b.x > a.x ? vNormal.x : -vNormal.x) : (b.y > a.y ? vNormal.y : -vNormal.y); }
  }
  for (int k = 0; k < VOIDS; k++) {               // a doorway in the notch of an L is on the edge of that
    vec2 a = position.xy - roomVoid[k].xy, b = roomVoid[k].zw - position.xy, e = min(a, b); float off = min(e.x, e.y);
    if (off > within_ && off > -0.5) { within_ = off; outward = e.x < e.y ? (a.x < b.x ? vNormal.x : -vNormal.x) : (a.y < b.y ? vNormal.y : -vNormal.y); }
  }
  vOut = (more >> 25 & 1u) == 1u ? smoothstep(-0.06, 0.24, within_ + 0.25 * outward * smoothstep(-0.04, 0.06, within_)) : float(more >> 24 & 1u); vEdge = float(more >> 26) / 63.0;
  vLight = texelFetch(lightMap, there, 0).rgb * pow(max(skyOut, vec3(1e-6)), vec3(vOut)) + texelFetch(lightMap, there + ivec2(0, lightRows), 0).rgb * pow(max(lampOut, 1e-6), vOut);
  if (vOut > 0.5 && inShed(position + 0.04 * vNormal)) { float x = dot(vLight, vec3(0.2126, 0.7152, 0.0722)) / max(usualOut, 1e-6); vLight *= lifted(x) / max(x, 1e-5); }      // see scene.glsl
  float less = higher(position); vLight *= less;
  vPane = texelFetch(lightMap, there + ivec2(0, lightRows * 2), 0).rgb * less; vShade = inShade;
  gl_Position = view * vec4(vPlace, 1.0);
}
