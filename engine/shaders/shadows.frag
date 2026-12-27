#version 450
#extension GL_GOOGLE_include_directive : require
// How much of the sun and of each lamp gets to what is seen, once for each dot, before anything is coloured. While colouring, it
// would be worked out several times for a dot: things are made of triangles about as small as that.
// First for every fourth dot; then for all of them, but only where those around it do not agree: at the edges of shadows and of things.
#define SCENE set = 3, binding = 0
#include "scene.glsl"
#include "common.glsl"
#include "lens.glsl"
#include "folded.glsl"
#define LAMPS set = 3, binding = 1
#include "lamps.glsl"
layout(set = 3, binding = 2) uniform Here { Lens lens; int rough, sheets; };          // rough: only every fourth dot
layout(set = 2, binding = 0) uniform sampler2D depth;
layout(set = 2, binding = 1) uniform sampler2D facing;
layout(set = 2, binding = 2) uniform sampler2D sunMap;
layout(set = 2, binding = 3) uniform sampler2D sunNearMap;
layout(set = 2, binding = 4) uniform sampler2D bulbMap;
layout(set = 2, binding = 7) uniform sampler2D beamOne;       // what each beam sees
layout(set = 2, binding = 8) uniform sampler2D beamTwo;
layout(std140, set = 3, binding = 3) uniform Moved {          // the same as struct Moved in look.cpp
  mat4 beamView[2]; vec4 beamAt[2], beamWay[2], beamEdge[2];  // at, how near it starts; way, how focused; from which cosine to which, and how far sideways a dot of its picture is a metre away
  vec4 spotAt[8], spotWay[8], spotEdge[8];                    // the same of those without shadows; edge.z: how far they reach
  vec4 darkAll, dark[16]; int darkMany;                       // balls in place of what moves, and one around them all
};
layout(set = 2, binding = 5) uniform sampler2DArray roughly;
layout(set = 2, binding = 6) uniform sampler2DArray grainy;   // and before it was evened out: there a thin shadow still shows       // what the first time gave
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result[4];          // a slot for each number: the sun has the first when it is out, lamps the others
#define SPARING
#include "shadows.glsl"
vec3 placeOf(ivec2 one, float z) { return lens.eye.xyz + wayOf(lens, (vec2(one) + 0.5) / screen) * lens.eye.w / z; }
float sunHere(vec3 place, vec3 plane, ivec2 one, float z) {
  float away = dot(plane, -sunWay), hollow = 0.05; vec3 n = plane;
  // From behind: only leaves let it through, and there it is the other side that counts. Almost along it: something round, that may still face the sun.
  if (away < -0.25) n = plane = -plane; else if (away < 0.05) n = normalize(plane - sunWay * (0.06 - away));
  for (int k = 0; k < 2; k++) {                           // inside something hollow, what is next to a place leans towards it
    ivec2 next = one + (k == 0 ? ivec2(1, 0) : ivec2(0, 1)); float d = texelFetch(depth, min(next, ivec2(screen) - 1), 0).r;
    if (abs(d - z) < 0.01 * z && dot(unfolded(texelFetch(facing, min(next, ivec2(screen) - 1), 0).rg) - plane, placeOf(next, d) - place) < -1e-6) hollow = 1.0;
  }
  return sunlightAt(place, plane, n, hollow);
}
// How much light a lamp gives there, if nothing is in the way.
float giving(int k, vec3 place) {
  if (any(lessThan(place, bulbFrom[k].xyz - 0.03)) || any(greaterThan(place, bulbTo[k].xyz + 0.03))) return 0.0;
  vec3 to = bulbAt[k].xyz - place, l = normalize(to), q = l * l;
  return dot(q, mix(bulbHigh[k].xyz, bulbLow[k].xyz, step(0.0, l))) / 3.14159 / (dot(to, to) + bulbLight[k].w) * lum(bulbLight[k].rgb);
}
// Whether a dot of the rough picture lies in the same plane.
float sameAs(ivec2 one, vec3 plane, float level, float far) { float d = texelFetch(depth, one * 2, 0).r; return d > 1e-6 && abs(dot(plane, placeOf(one * 2, d) - lens.eye.xyz) - level) < far ? 1.0 : 0.0; }
// What the rough picture says here, where the dots around agree: a bit for each of the four that they do. A shadow that fades slowly is read in between.
uint between(int sheet, ivec2 n0, ivec2 n1, ivec2 n2, ivec2 n3, vec4 share, inout vec4 found) {
  vec4 p = texelFetch(roughly, ivec3(n0, sheet), 0), q = texelFetch(roughly, ivec3(n1, sheet), 0), r = texelFetch(roughly, ivec3(n2, sheet), 0), s = texelFetch(roughly, ivec3(n3, sheet), 0);
  vec4 sum = (p * share.x + q * share.y + r * share.z + s * share.w) / dot(share, vec4(1.0)); bvec4 in_ = greaterThan(share, vec4(0.0));
  if (!in_.x) p = sum; if (!in_.y) q = sum; if (!in_.z) r = sum; if (!in_.w) s = sum;
  vec4 wide = max(max(p, q), max(r, s)) - min(min(p, q), min(r, s));
  p = texelFetch(grainy, ivec3(n0, sheet), 0); q = texelFetch(grainy, ivec3(n1, sheet), 0); r = texelFetch(grainy, ivec3(n2, sheet), 0); s = texelFetch(grainy, ivec3(n3, sheet), 0);
  if (!in_.x) p = sum; if (!in_.y) q = sum; if (!in_.z) r = sum; if (!in_.w) s = sum;
  wide = max(wide, (max(max(p, q), max(r, s)) - min(min(p, q), min(r, s))) * 0.35);
  bvec4 done = lessThan(wide, vec4(0.16)); found = mix(found, sum, done);
  return uint(dot(vec4(done), vec4(1.0, 2.0, 4.0, 8.0)));
}
float spotHere(int k, vec3 place) {
  vec3 to = place - spotAt[k].xyz; float far = length(to), ahead = dot(to, spotWay[k].xyz) / far;
  if (ahead < spotEdge[k].x || far < spotAt[k].w) return 0.0;
  return pow(ahead, spotWay[k].w) * smoothstep(spotEdge[k].x, spotEdge[k].y, ahead) * (1.0 - smoothstep(0.85, 1.0, far / spotEdge[k].z));
}
// How much of a beam gets there: how it is spread, and what stands in it.
float beamHere(int k, vec3 plane, vec3 place, float turn) {
  vec3 to = place - beamAt[k].xyz; float far = length(to), ahead = dot(to, beamWay[k].xyz) / far;
  if (ahead < beamEdge[k].x || far < beamAt[k].w) return 0.0;
  float part = pow(ahead, beamWay[k].w) * smoothstep(beamEdge[k].x, beamEdge[k].y, ahead), lit = 0.0;
  vec4 p = beamView[k] * vec4(place + plane * (0.002 + 0.004 * far), 1.0); vec2 spot = vec2(p.x, -p.y) / p.w * 0.5 + 0.5; float here = p.z / p.w;
  for (int n = 0; n < 8; n++) {
    float r = 2.6 / 2048.0 * sqrt((float(n) + 0.5) / 8.0), a = float(n) * 2.4 + turn; vec2 one_ = clamp(spot + r * vec2(cos(a), sin(a)), 0.0005, 0.9995);
    lit += step(k == 0 ? textureLod(beamOne, one_, 0.0).r : textureLod(beamTwo, one_, 0.0).r, here * 1.002);
  }
  return part * lit / 8.0;
}
// What moves is not in the lamps' own pictures: balls stand in for it.
float darkened(vec3 place, vec3 way, float far, float wide) {
  vec3 to = darkAll.xyz - place; float along = clamp(dot(to, way), 0.0, far);
  if (darkMany == 0 || length(to - way * along) > darkAll.w + 0.5 * wide + 0.02 * along) return 1.0;
  float left = 1.0;
  for (int k = 0; k < darkMany; k++) {
    to = dark[k].xyz - place; along = dot(to, way); float size = dark[k].w;
    if (along <= size * 0.5 || along > far - size || dot(to, to) < size * size * 2.0) continue;
    float soft = max(wide * along / max(far, 0.01), 0.0015 + 0.004 * along);
    left *= 1.0 - (1.0 - smoothstep(size - soft, size + soft, length(to - way * along))) * min(size * size / (soft * soft), 1.0);
  }
  return left;
}
void main() {
  ivec2 one = ivec2(gl_FragCoord.xy) * (rough > 0 ? 2 : 1); float z = texelFetch(depth, one, 0).r;
  for (int k = 0; k < 4; k++) result[k] = vec4(1.0);
  if (z < 1e-6) return;
  vec3 place = placeOf(one, z), plane = unfolded(texelFetch(facing, one, 0).rg);
  // No lists that are read by number: the graphics card keeps those in slow memory. done: a bit for each slot.
  vec4 a = vec4(1.0), b = vec4(1.0), c = vec4(1.0), d = vec4(1.0); uint done = 0u;
  if (rough == 0) {
    ivec2 low = one / 2, most = ivec2(screen) / 2 - 1; vec2 part = vec2(one - low * 2) * 0.5; float level = dot(plane, place - lens.eye.xyz), far = 0.004 * length(place - lens.eye.xyz) + 0.001;
    ivec2 n0 = min(low, most), n1 = min(low + ivec2(1, 0), most), n2 = min(low + ivec2(0, 1), most), n3 = min(low + 1, most);
    vec4 share = vec4(1.05 - part.x, 0.05 + part.x, 1.05 - part.x, 0.05 + part.x) * vec4(vec2(1.05 - part.y), vec2(0.05 + part.y))
      * vec4(sameAs(n0, plane, level, far), sameAs(n1, plane, level, far), sameAs(n2, plane, level, far), sameAs(n3, plane, level, far));       // none for what is on something else
    tiny = dot(vec4(greaterThan(share, vec4(0.0))), vec4(1.0)) < 1.5;
    if (!tiny) {
      done = between(0, n0, n1, n2, n3, share, a);
      if (sheets > 1) done |= between(1, n0, n1, n2, n3, share, b) << 4;
      if (sheets > 2) done |= between(2, n0, n1, n2, n3, share, c) << 8;
      if (sheets > 3) done |= between(3, n0, n1, n2, n3, share, d) << 12;
    }
  }
  if (sunOn > 0.5 && (done & 1u) == 0u) a.x = sunHere(place, plane, one, z);
  float turn = evenly(), all = 0.0;
  for (int k = 0; k < bulbMany; k++) all += giving(k, place);              // to know which ones matter
  for (int k = 0; k < bulbMany; k++) {
    int own = int(bulbLow[k].w), slot = own / 64 - 1;
    if (slot < 0 || (done >> slot & 1u) == 1u) continue;
    float full = giving(k, place);
    if (full <= 0.0) continue;
    vec3 to = bulbAt[k].xyz - place; float far = length(to), up = dot(plane, to) / far;
    // A round thing that turns away from it: its flat pieces already do a little sooner.
    vec3 side = up < 0.03 ? normalize(plane + to / far * (0.04 - up)) : plane;
    float seen = up < -0.2 ? 0.0 : own % 64 >= 62 ? beamHere(own % 64 - 62, plane, place, turn) : own % 64 >= 40 ? spotHere(own % 64 - 40, place) : darkened(place, to / far, far, bulbAt[k].w) * bulbShade(own % 64, side, -to / far, far, bulbAt[k].w, turn, tiny || full < 0.03 * all); ivec4 which = ivec4(slot) - ivec4(0, 1, 2, 3);
    a = mix(a, vec4(seen), equal(which, ivec4(0))); b = mix(b, vec4(seen), equal(which, ivec4(4))); c = mix(c, vec4(seen), equal(which, ivec4(8))); d = mix(d, vec4(seen), equal(which, ivec4(12)));
  }
  result[0] = a; result[1] = b; result[2] = c; result[3] = d;
}
