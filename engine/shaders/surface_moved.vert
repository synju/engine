#version 450
#extension GL_GOOGLE_include_directive : require
// The same as surface.vert for things that move. They are not in the stored light: how much gets to each of six sides is told, see around.cpp.
#define SCENE set = 1, binding = 0
#include "scene.glsl"
layout(set = 1, binding = 1) uniform Body { mat4 body; vec4 six[6]; float outside, one, other, part; };
layout(location = 0) in vec3 position;
layout(location = 1) in vec2 folded;
layout(location = 2) in vec2 uv;
layout(location = 3) in uint more;
layout(location = 0) out vec3 vPlace;
layout(location = 1) centroid out vec3 vNormal;
layout(location = 2) centroid out vec3 vLight;
layout(location = 3) out vec3 vOwn;
layout(location = 4) out vec2 vUv;
layout(location = 5) centroid out float vEdge;
layout(location = 6) centroid out float vOut;
layout(location = 7) flat out vec3 vZones;       // what it mirrors, see Place in movers.h
invariant gl_Position;
void main() {
  vec3 way = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));
  if (way.z < 0.0) way.xy = (1.0 - abs(way.yx)) * vec2(way.x < 0.0 ? -1.0 : 1.0, way.y < 0.0 ? -1.0 : 1.0);
  vec4 here = body * vec4(position, 1.0);
  vPlace = here.xyz; vOwn = position; vNormal = normalize(mat3(body) * way); vUv = uv; vEdge = float(more >> 26) / 63.0; vOut = outside; vZones = vec3(one, other, part);
  vec3 part = vNormal * vNormal;
  vLight = part.x * six[vNormal.x > 0.0 ? 0 : 1].rgb + part.y * six[vNormal.y > 0.0 ? 2 : 3].rgb + part.z * six[vNormal.z > 0.0 ? 4 : 5].rgb;
  if (vOut > 0.5 && inShed(vPlace)) { float x = dot(vLight, vec3(0.2126, 0.7152, 0.0722)) / max(usualOut, 1e-6); vLight *= lifted(x) / max(x, 1e-5); }      // see scene.glsl
  gl_Position = view * here;
}
