#version 450
#extension GL_GOOGLE_include_directive : require
// How a surface looks: what it is made of, dirt and wear, and all light that falls on it. Carried over from drone-nn's web view.
// Built once for each kind of material, see SURFACES in CMakeLists.txt.
#define SCENE set = 3, binding = 0
#include "scene.glsl"
#define NOISE set = 2, binding = 0
#include "common.glsl"
layout(set = 2, binding = 1) uniform sampler2D aoMap;
layout(set = 2, binding = 2) uniform sampler2D groundMap;
layout(set = 2, binding = 3) uniform samplerCubeArray roomMap;
layout(set = 2, binding = 4) uniform sampler2D sunMap;
layout(set = 2, binding = 5) uniform sampler2D bulbMap;
layout(set = 2, binding = 6) uniform sampler2D diffMap;
layout(set = 2, binding = 7) uniform sampler2D normalMap;
layout(set = 2, binding = 8) uniform sampler2D roughMap;
layout(set = 2, binding = 9) uniform sampler2D rows;
layout(set = 2, binding = 10) uniform sampler2D shadeMap;
layout(set = 2, binding = 11) uniform sampler2D sunNearMap;
#ifndef GLASS
#define KNOWN                                     // its shadows were worked out before, see shadows.frag
layout(set = 2, binding = 12) uniform sampler2D knownDepth;
layout(set = 2, binding = 13) uniform sampler2DArray knownMap;
#else
layout(set = 2, binding = 12) uniform sampler2D mirrorMap;     // what one pane mirrors, see Look::mirror
layout(set = 2, binding = 13) uniform sampler2D beamOne;       // what each beam sees
layout(set = 2, binding = 14) uniform sampler2D beamTwo;
#endif
#define LAMPS set = 3, binding = 1
#include "lamps.glsl"
layout(std140, set = 3, binding = 2) uniform Look {
  vec3 colour; float rough; vec3 under; float metal; vec3 tint; float through;
  float bump, grain, glow, coat, wear, underMetal, saturation, value, shade, dirt, grime, age;
  float turnBy, mown; int lamp; float dyed; vec2 keep, snap, many, from; float rowsMany, rowStep, along;       // lamp: which kind it belongs to, -1 for none
};
layout(location = 0) in vec3 vPlace;
layout(location = 1) centroid in vec3 vNormal;    // centroid: never read beyond the edge of a thin part
layout(location = 2) centroid in vec3 vLight;
layout(location = 4) in vec2 vUv;
layout(location = 5) centroid in float vEdge;
layout(location = 6) centroid in float vOut;
#ifdef LAWN
layout(location = 7) centroid in vec3 vGrass;
#elif defined(MOVES)
layout(location = 7) flat in vec3 vZones;
layout(location = 3) in vec3 vOwn;                // the place on the thing itself: patterns stay put when it moves
#else
layout(location = 8) centroid in vec3 vPane;
layout(location = 9) centroid in vec2 vShade;
#endif
layout(location = 0) out vec4 result_;
#include "shadows.glsl"
#define dUp(x) (dFdy(x) * upward)                 // how something changes towards the top of the picture
// Light as it will be seen, 0 to 1, for the smoothing of edges: averaged as plain light, a
// sliver of something sunlit would turn its whole pixel white. squeeze: the exposure, 0 for plain light.
vec3 seen(vec3 c) { return squeeze > 0.0 ? c * squeeze / (1.0 + max(c.r, max(c.g, c.b)) * squeeze) : c; }

// What is reflected, a picture for each room, garage, shed and at last the yard. Everything reflects the place it is in itself,
// wherever it is looked at from; in a doorway one turns into the other. roomOnly: just that one, -1 for all.
int zoneA, zoneB; float zoneMix, cubeHere;
void findZone() {
  zoneMix = 0.0;
  if (roomOnly >= 0) { zoneA = zoneB = roomOnly; }
#ifdef MOVES
  else { zoneA = int(vZones.x + 0.5); zoneB = int(vZones.y + 0.5); zoneMix = vZones.z; }
#else
  else {
    int last = roomMany - 1, first = vOut > 0.5 ? roomAreas : 0, end = vOut > 0.5 ? last : roomAreas; float a = 1e3, b = 1e3; zoneA = zoneB = last;
    for (int k = first; k < end; k++) {
      vec3 d = abs(vPlace - 0.5 * (roomLow[k].xyz + roomHigh[k].xyz)) - 0.5 * (roomHigh[k].xyz - roomLow[k].xyz); float off = max(d.x, max(d.y, d.z));
      if (off < a) { b = a; zoneB = zoneA; a = off; zoneA = k; } else if (off < b) { b = off; zoneB = k; }
    }
    float yard = vOut > 0.5 ? smoothstep(0.02, 0.12, a) : 0.0;
    if (yard > 0.0) { zoneB = last; zoneMix = yard; } else zoneMix = max(0.0, 0.5 - (b - a) * 5.0);
  }
#endif
  cubeHere = max(mix(zoneA >= roomAreas ? usualOut : usualLight, zoneB >= roomAreas ? usualOut : usualLight, zoneMix), 1e-6);
}
vec3 zoneLit(vec3 way, float level, bool near_) {          // beside what most of that place gets
  vec3 sum = vec3(0.0);
  for (int m = 0; m < 2; m++) {
    int k = m == 0 ? zoneA : zoneB; float part = m == 0 ? 1.0 - zoneMix : zoneMix; vec3 d = way;
    if (part < 0.004 || roomEye[k].w <= 0.0) continue;
    if (near_) { vec3 far = max((roomHigh[k].xyz - vPlace) / way, (roomLow[k].xyz - vPlace) / way); d = vPlace + way * max(min(far.x, min(far.y, far.z)), 0.0) - roomEye[k].xyz; }
    sum += part * textureLod(roomMap, vec4(d, float(k)), level).rgb / roomEye[k].w;
  }
  return sum;
}
#ifdef MOVES
#define OWN vOwn
#else
#define OWN vPlace
#endif

vec3 hueSat(vec3 c) {
  float high = max(c.r, max(c.g, c.b)), low = min(c.r, min(c.g, c.b));
  float s = high > 0.0 ? (high - low) / high : 0.0, t = min(s * saturation, 1.0);
  vec3 pure = high > low ? (high - c) / (high - low) : vec3(0.0);
  return high * value * (1.0 - t * pure);
}
vec3 leaning(vec2 two) { two = two * 2.0 - 1.0; return vec3(two, sqrt(max(1.0 - dot(two, two), 0.0))); }     // its picture only holds two of the three
vec3 bent(vec3 n, float height, float far) {             // a bump from how a height changes on screen
  vec3 a = dFdx(vPlace), b = dUp(vPlace), r1 = cross(b, n), r2 = cross(n, a);
  float det = dot(a, r1);
  vec3 slope = sign(det) * (dFdx(height) * r1 + dUp(height) * r2) * far;
  return normalize(abs(det) * n - slope);
}
// What things of one colour are made of, close by. Brushed: fine lines along something. Scratched: a few thin, long ones, in places.
float brushed(vec3 p, vec3 n) { return clamp((cloud(abs(n.z) < 0.8 ? vec3(p.xy * 420.0, p.z * 5.0) : vec3(p.x * 5.0, p.yz * 420.0), 3, 0.6) - 0.5) * 2.4 + 0.5, 0.0, 1.0); }
float scratched(vec3 p, float much) {
  float seen_ = 1.0 - smoothstep(0.0025, 0.004, length(fwidth(vPlace))); if (seen_ <= 0.0) return 0.0;      // too far to see any
  float where_ = smoothstep(0.56 - 0.1 * much, 0.7 - 0.1 * much, cloud(p * 6.0 + 5.0, 3, 0.6));
  if (where_ <= 0.0) return 0.0;
  float a = abs(noise(vec3(dot(p, vec3(61.0, 13.0, -47.0)), dot(p, vec3(-3.0, 5.0, 4.0)), 3.0))), b = abs(noise(vec3(dot(p, vec3(-29.0, 58.0, 44.0)), dot(p, vec3(4.0, 3.0, -4.0)), 17.0)));
  return seen_ * where_ * max(1.0 - smoothstep(0.0, 0.035, a), 1.0 - smoothstep(0.0, 0.03, b));
}
// Noise for what is only there close by, so inside a branch: how fine is said by hand, and slanted, or on something flat its squares show.
float fineNoise(vec3 p, float often, float dot_) {
  p = vec3(dot(p, vec3(0.36, 0.48, -0.8)), dot(p, vec3(-0.8, 0.6, 0.0)), dot(p, vec3(0.48, 0.64, 0.6))) * often;
  return textureLod(noiseMap, p / 32.0, log2(max(dot_ * often, 1.0))).r * 2.0 - 1.0;
}
// How low rain falls there: the highest thing over that spot, from the picture of the plot from above (cover in fast/coarse.c).
float rainTop(vec2 p) {
  vec2 q = (p - groundBox.xy) * groundBox.zw;
  return any(lessThan(q, vec2(0.0))) || any(greaterThan(q, vec2(1.0))) ? -1.0 : textureLod(groundMap, q, 0.0).g * 12.75;
}
// How much rain gets to a place, 0 to 1: what sticks out above it keeps it off, less and less towards its edge, where it drips and splashes.
float rainOn(vec3 p, vec3 n) {
  vec2 at = p.xy + n.xy * 0.12 + 0.16 * (vec2(cloud(vec3(p.xy * 6.0, p.z * 2.0), 3, 0.6), cloud(vec3(p.yx * 6.0, 7.0 + p.z * 2.0), 3, 0.6)) - 0.5); float sum = 0.0, turn = evenly();
  for (int k = 0; k < 18; k++) { float a = float(k) * 2.4 + turn, r = 0.26 * sqrt((float(k) + 0.5) / 18.0); sum += smoothstep(-0.16, -0.08, p.z - rainTop(at + r * vec2(cos(a), sin(a)))); }
  return smoothstep(0.0, 1.0, sum / 18.0);
}
// The same for a window: its glass is in the wall, and rain blows against it from whichever side is outside.
float rainAt(vec3 p, vec3 n) {
  for (int k = 0; k < ZONES; k++) if (k < roomAreas && all(greaterThan(p, roomLow[k].xyz + 0.02)) && all(lessThan(p, roomHigh[k].xyz - 0.02)) && inVoid(p.xy) < 0.02) return 0.0;
  return abs(n.z) > 0.6 ? rainOn(p, vec3(0.0)) : max(rainOn(p, n * 6.7), rainOn(p, n * -6.7));
}
// Drops on something smooth. x, y: which way they bend its surface, z: how much of it is water there.
// Each lands, grows as more falls on it, and is gone in the end; another lands somewhere else. The clock only runs while it rains.
vec3 beads(vec2 p, float size, float own, float rate) {
  vec2 q = p / size, c = floor(q); float t = rained.x * rate * (0.6 + 0.8 * hash(vec3(c, own + 11.0))) + 7.0 * hash(vec3(c, own + 13.0)), turn = mod(floor(t), 61.0), f = fract(t); own += turn * 14.0;
  float luck = hash(vec3(c, own));
  if (luck < 0.3) return vec3(0.0);
  float odd = hash(vec3(c, own + 6.0)) - 0.5, wide = (0.1 + 0.26 * hash(vec3(c, own + 3.0)) * luck) * smoothstep(0.0, 0.03, f) * (0.6 + 0.4 * f) * (1.0 - smoothstep(0.94, 1.0, f)) + 1e-4;
  vec2 off = (fract(q) - 0.5 - (0.5 - wide) * 1.6 * (vec2(hash(vec3(c, own + 5.0)), hash(vec3(c, own + 8.0))) - 0.5)) / wide;
  float d = length(off * vec2(1.0 + 0.3 * odd, 1.0 - 0.3 * odd)); d *= 1.0 + 0.7 * odd * off.x * off.y / max(d * d, 1e-4); return vec3(off, 1.0) * (1.0 - smoothstep(0.8, 1.0, d));
}
// And those that run down, with a thin wet track above them. p: across, and how high.
vec3 runs(vec2 p, float wide, float own) {
  float c = floor(p.x / wide), a = hash(vec3(c, own, 1.0)), b = hash(vec3(c, own, 2.0)), long_ = 0.35 + 0.5 * a, t = p.y / long_ + rained.x * (0.12 + 0.35 * b) + a * 9.0, f = fract(t), turn = floor(t);
  if (hash(vec3(c, own, turn)) < 0.35) return vec3(0.0);
  float mid = 0.5 + 0.22 * sin(p.y * 31.0 + a * 40.0) * b + 0.1 * sin(p.y * 83.0 + b * 40.0), x = (p.x / wide - c - mid) * wide;
  float head = 0.0034 + 0.002 * b, y = (f - 0.03) * long_, slim = head * 0.5 * (1.0 - smoothstep(0.1, 0.75, f));
  vec2 off = vec2(x, y) / vec2(head, head * 1.5); float d = length(off);
  if (d < 1.0) return vec3(off, 1.0) * (1.0 - smoothstep(0.8, 1.0, d));
  return y > 0.0 && slim > 0.0004 ? vec3(x / slim * 0.7, 0.0, 0.8) * (1.0 - smoothstep(0.7, 1.0, abs(x) / slim)) : vec3(0.0);
}
// Water on a smooth surface outside: drops where it lies, drops and runs where it stands. Returns how much of this spot is water, and bends n.
float watered(inout vec3 n, vec3 flat_, float much) {
  // Further away they fade, all alike: how large the picture is must not change which there are.
  float up_ = abs(flat_.z), clear_ = (1.0 - smoothstep(3.0, 9.0, distance(eye, vPlace))) * (1.0 - smoothstep(0.005, 0.014, length(fwidth(vPlace))));
  if (much * clear_ < 0.01) return 0.0;
  #ifdef LEAF
  const float LIES = 0.45;
#else
  const float LIES = 0.8;
#endif
  bool lies = up_ > LIES, side = abs(flat_.x) > abs(flat_.y);
  vec2 p = lies ? vPlace.xy : vec2(side ? vPlace.y : vPlace.x, vPlace.z);
  vec3 one = beads(p, 0.019, 1.0, 0.13), two = beads(p, 0.008, 2.0, 0.21), w = one.z > 0.01 ? one : two * smoothstep(0.25, 0.45, much);
#ifndef LEAF
  if (!lies) { vec3 r_ = runs(p, 0.05, 1.0); if (r_.z < 0.01) r_ = runs(p + 0.021, 0.083, 4.0); if (r_.z > 0.01) w = r_; }
#endif
  float least = 1.0 - hash(vec3(floor(p / 0.019), 21.0)); w *= smoothstep(least, least + 0.2, much * 1.2) * clear_;
  vec3 a = lies ? vec3(1.0, 0.0, 0.0) : side ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), b = lies ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0);
  n = normalize(n + (a * w.x + b * w.y) * 0.75);
  return w.z;
}
// The shade of what stands on the ground outside. More light comes from above than from the sides.
float groundShade(vec3 n) {
  vec2 p = (vPlace.xy - groundBox.xy) * groundBox.zw;
  if (vOut < 0.5 || n.z < 0.7 || vPlace.z > 0.2 || any(lessThan(p, vec2(0.0))) || any(greaterThan(p, vec2(1.0)))) return 1.0;
  return mix(pow(texture(groundMap, p).r, 1.7), 1.0, smoothstep(0.1, 0.2, vPlace.z));
}
float sunlight(vec3 n) {
  vec3 plane = cross(dFdx(vPlace), dUp(vPlace)); float size = length(plane);
  plane = size > 0.0 ? plane * (dot(plane, n) < 0.0 ? -1.0 : 1.0) / size : n;
  return sunlightAt(vPlace, plane, n, dot(dFdx(n), dFdx(vPlace)) + dot(dUp(n), dUp(vPlace)) < 0.0 ? 1.0 : 0.05);   // right next to a place only so inside something hollow
}
// Four dots next to each other share what they see of the sun: each looked other ways, so on something round there is no grain.
float sunShared(vec3 n) {
  float own = sunlight(n), part = own; vec2 side = 0.5 - mod(floor(gl_FragCoord.xy), 2.0);
  part += side.x * dFdx(own); part += side.y * dFdy(part);
  return scattered && length(fwidth(n)) < 0.3 ? clamp(part, 0.0, 1.0) : own;
}
// What is known of the shadows here: the sun and up to 15 lamps, a slot each. At an edge a dot is of two things, and only one
// of them was worked out: then from the dot beside it that lies in the same plane as this.
uvec4 known; bool knows = false;                         // four in each number
float knownOf(int slot) { uint four = slot < 4 ? known.x : slot < 8 ? known.y : slot < 12 ? known.z : known.w; return float(four >> (slot % 4) * 8 & 255u) / 255.0; }
// LEAN: all there is to know was worked out. Without the code to do it here, see Look::draw.
#if defined(LEAN) && defined(KNOWN)
#define SUN(other) knownOf(0)
#else
#undef LEAN
#define SUN(other) (knows ? knownOf(0) : other)
#endif
void findKnown() {
#ifdef KNOWN
  if (aoOn < 0.5) return;
  ivec2 at = ivec2(gl_FragCoord.xy), most = ivec2(screen) - 1, best = at; float z = gl_FragCoord.z;
#ifdef LAWN
  // Blades are not among what was worked out: they take the shadows of the ground right behind them. In front of something further away, of the ground they stand on, a little lower in the picture.
  float far_ = distance(eye, vPlace); bool ground_ = false;
  for (int k = 0; k < 5 && !ground_; k++) {
    ivec2 one = min(at + ivec2(0, k == 0 ? 0 : 3 << (k * 2 - 1)), most); float there = texelFetch(knownDepth, one, 0).r;
    if (there > 1e-6 && far_ * abs(z / there - 1.0) < 0.3) { best = one; ground_ = true; }
  }
#ifndef LEAN
  if (!ground_) return;
#endif
#else
  vec2 slope = clamp(vec2(dFdx(z), dFdy(z)), -0.2 * z, 0.2 * z);
  float least = abs(texelFetch(knownDepth, at, 0).r - z);
  if (least > 0.002 * z + 0.6 * (abs(slope.x) + abs(slope.y))) for (int k = 0; k < 9; k++) {
    ivec2 off = ivec2(k % 3, k / 3) - 1, one = clamp(at + off, ivec2(0), most); float d = abs(texelFetch(knownDepth, one, 0).r - z - dot(slope, vec2(off)));
    if (d < least) { least = d; best = one; }
  }
#endif
  known = uvec4(packUnorm4x8(texelFetch(knownMap, ivec3(best, 0), 0)), packUnorm4x8(texelFetch(knownMap, ivec3(best, 1), 0)), packUnorm4x8(texelFetch(knownMap, ivec3(best, 2), 0)), packUnorm4x8(texelFetch(knownMap, ivec3(best, 3), 0)));
  knows = true;
#ifdef LAWN
  if (sunOn > 0.5 && sunWay.z < -0.05) {          // where the ray of the sun through this place meets the ground: so a shadow breaks up between the blades
    vec3 foot = vPlace + sunWay * min(max(vPlace.z, 0.0) / -sunWay.z, 0.4); vec4 seen_ = view * vec4(foot, 1.0);
    if (seen_.w > 0.01) {
      ivec2 one = ivec2((vec2(seen_.x, -seen_.y) / seen_.w * 0.5 + 0.5) * screen); float there = texelFetch(knownDepth, clamp(one, ivec2(0), most), 0).r;
      if (all(greaterThanEqual(one, ivec2(0))) && all(lessThanEqual(one, most)) && there > 1e-6 && distance(eye, foot) * abs(seen_.z / seen_.w / there - 1.0) < 0.15) known.x = known.x & 0xffffff00u | packUnorm4x8(texelFetch(knownMap, ivec3(one, 0), 0)) & 255u;
    }
  }
#endif
#endif
}
// How much a beam counts here. Outside by day less; and in a garage eyes make as much more of it as of the rest of the light there.
float beamPart() {
  if (vOut <= 0.0) return 1.0;
  float much = beamOut;
  if (vOut > 0.5 && inShed(vPlace + 0.04 * vNormal)) much = min(much * clamp(pow(max(unlifted(lum(max(vLight, 0.0)) / max(usualOut, 1e-6)), 1e-5), -0.68), 1.0, 14.0), max(much, 1.0));      // at night it counts in full as it is
  return mix(1.0, much, vOut);
}
// What all lamps give a white surface here, and in bright_ how they shine in something smooth.
vec3 bulbsHere(vec3 n, vec3 out_, vec3 eye, vec3 f0, float r, float facing, float rest, out vec3 bright_) {
  vec3 sum = vec3(0.0), all_ = vec3(0.0); vec2 even_ = vec2(0.0); bright_ = vec3(0.0);
  vec3 plane = cross(dFdx(vPlace), dUp(vPlace)); float size = length(plane), turn = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715)))) * 6.2832;
  plane = size > 0.0 ? plane * (dot(plane, out_) < 0.0 ? -1.0 : 1.0) / size : out_;
  for (int k = 0; k < BULBS; k++) {
    if (k >= bulbMany) break;
    if (any(lessThan(vPlace, bulbFrom[k].xyz)) || any(greaterThan(vPlace, bulbTo[k].xyz))) continue;       // it does not get here
    vec3 to = bulbAt[k].xyz - vPlace, middle_ = to, long_ = bulbAxis[k].xyz; float d2 = dot(to, to), wide = bulbAt[k].w, far = sqrt(d2), half_ = length(long_), over = 1.0 / (d2 + bulbLight[k].w);
    if (half_ > 0.04) {                             // a tube shines along all of its length: the light of a line, and where most of it comes from
      vec3 u = long_ / half_; float s = dot(to, u), h2 = max(d2 - s * s, 0.0) + bulbAxis[k].w * bulbAxis[k].w + 0.0002, h = sqrt(h2), a = s - half_, b = s + half_, wide_ = max(atan(b / h) - atan(a / h), 1e-4);
      over = wide_ / (h * 2.0 * half_); to += u * (0.5 * log((b * b + h2) / (a * a + h2)) * h / wide_ - s);
    }
    vec3 l = normalize(to), way_ = middle_ / far, q = l * l;
    float seen_ = dot(q, mix(bulbHigh[k].xyz, bulbLow[k].xyz, step(0.0, l))) / 3.14159 * over, most = seen_ * lum(bulbLight[k].rgb);
    float nl = dot(n, l), flat_ = dot(out_, l);
    int own_ = int(bulbLow[k].w), slot = own_ / 64 - 1; own_ %= 64;
    float least_ = own_ >= 40 ? bulbLeast * 0.04 : bulbLeast;
    if (most < least_ || flat_ <= 0.0 || nl <= 0.0) continue;
    float part = seen_ * smoothstep(0.0, 0.06, flat_) * smoothstep(least_, least_ * 2.0, most);
    if (own_ < 40) part *= mix(1.0, lampOut, vOut);
    if (part <= 0.0) continue;
    all_ += bulbLight[k].rgb * part * nl; float full = lum(bulbLight[k].rgb) * part * flat_, before = part; even_.y += full;
    if (knows && slot >= 0) { part *= knownOf(slot); all_ -= bulbLight[k].rgb * before * nl; even_.y -= full; full = 0.0; }
#ifndef LEAN
    else part *= dot(plane, way_) > 0.01 ? bulbShade(own_, plane, -way_, far, wide, turn, tiny || full < 0.03 * (rest + even_.y)) : 0.0;
#endif
    if (part <= 0.0) continue;
    if (own_ >= 40) part *= beamPart();
    sum += bulbLight[k].rgb * part * nl; even_.x += full * part / before;
    float al = max(r * r, 0.004), line_ = 1.0;
    if (half_ > 0.04) {                             // what shines in something smooth is the part of it one sees there
      vec3 back_ = reflect(-eye, n), from_ = middle_ - long_, all2 = long_ * 2.0; float c_ = dot(back_, all2);
      l = from_ + all2 * clamp((dot(back_, from_) * c_ - dot(from_, all2)) / max(dot(all2, all2) - c_ * c_, 1e-5), 0.0, 1.0); far = max(length(l), 0.01); l /= far; wide = bulbAxis[k].w; line_ = al / min(al + half_ / far, 1.0);
    }
    vec3 h = normalize(eye + l); float big = min(al + wide / (2.0 * far), 1.0), nh = max(dot(n, h), 0.0), a2 = big * big, d = nh * nh * (a2 - 1.0) + 1.0, v = al * 0.5;
    float spec = a2 / (3.14159 * d * d) * (al * al) / a2 * 0.25 / ((nl * (1.0 - v) + v) * (facing * (1.0 - v) + v)) * line_;
    bright_ += bulbLight[k].rgb * part * nl * 3.14159 * min(spec, 30.0) * (f0 + (1.0 - f0) * pow(1.0 - clamp(dot(h, eye), 0.0, 1.0), 5.0));
  }
#ifdef LEAN
  return max(sum, 0.0);
#else
  // Four dots next to each other share how much they see of the lamps: each looked other ways, so together there is no grain.
  float own = even_.x / max(even_.y, 1e-6), other = fwidth(even_.y); vec2 side = 0.5 - mod(floor(gl_FragCoord.xy), 2.0);
  float shared_ = own + side.x * dFdx(own); shared_ += side.y * dFdy(shared_);
  if (other > 0.2 * even_.y) shared_ = own;       // the next one is on something else, or gets other lamps
  return max(sum + all_ * (clamp(shared_, 0.0, 1.0) - own), 0.0);
#endif
}
#ifdef GLASS
// Beams and spots on glass: the lamp itself, mirrored in it as a small bright spot, and what falls on it, for the dirt.
vec3 beamsHere(vec3 n, vec3 out_, vec3 eye, float r, float facing, out vec3 bright_) {
  vec3 sum = vec3(0.0); bright_ = vec3(0.0);
  for (int k = 0; k < BULBS; k++) {
    if (k >= bulbMany) break;
    int own_ = int(bulbLow[k].w) % 64;
    if (own_ < 40) continue;
    vec3 to = bulbAt[k].xyz - vPlace; float far = length(to), ahead = -dot(to, bulbWay[k].xyz) / far; vec3 l = to / far; float nl = dot(n, l);
    if (ahead < bulbEdge[k].x || far < bulbEdge[k].z || nl <= 0.0 || dot(out_, l) <= 0.0) continue;
    float part = pow(ahead, bulbWay[k].w) * smoothstep(bulbEdge[k].x, bulbEdge[k].y, ahead) / (far * far);
    if (own_ >= 62) {                             // something may stand in it
      vec4 p = beamSees[own_ - 62] * vec4(vPlace + out_ * (0.004 + 0.004 * far), 1.0); vec2 spot = clamp(vec2(p.x, -p.y) / p.w * 0.5 + 0.5, 0.0005, 0.9995);
      part *= step(own_ == 62 ? textureLod(beamOne, spot, 0.0).r : textureLod(beamTwo, spot, 0.0).r, p.z / p.w * 1.002);
    } else part *= 1.0 - smoothstep(0.85, 1.0, far / bulbEdge[k].w);
    vec3 lit = bulbLight[k].rgb * part * nl; lit *= beamPart(); sum += lit / 3.14159;
    vec3 h = normalize(eye + l); float al = max(r * r, 0.002), big = min(al + bulbAt[k].w / (2.0 * far), 1.0), nh = max(dot(n, h), 0.0), d = nh * nh * (big * big - 1.0) + 1.0, v = al * 0.5;
    float f = 0.04 + 0.96 * pow(1.0 - clamp(dot(h, eye), 0.0, 1.0), 5.0);
    bright_ += lit * min(al * al / (3.14159 * d * d) * 0.25 / ((nl * (1.0 - v) + v) * (facing * (1.0 - v) + v)), 200.0) * 2.0 * f / (1.0 + f);
  }
  return sum;
}
#endif
vec3 mirrored(vec3 way, float r) {                        // what the room looks like that way from here, beside what most of it gets
  return zoneLit(way, r * roomLevels, true);
}
vec2 shineOf(float r, float facing) {                     // Karis's fit
  vec4 q = r * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
  float a = min(q.x * q.x, exp2(-9.28 * facing)) * q.x + q.y;
  return vec2(-1.04, 1.04) * a + q.zw;
}

// Rounding can make the cosine a hair more than 1 where you look straight at something, and
// a power of less than nothing is no number at all: one such pixel, spread by the glow, is a black square.
float edgeOn(float cosine) { return pow(1.0 - clamp(cosine, 0.0, 1.0), 5.0); }

#if defined(LOOSE) || defined(ROWS) || defined(TILES) || defined(DIAMONDS)
#define SHUFFLED
// A picture repeated along a wall is easily seen. So here pieces of it change places (layouts.js).
vec3 dice(vec2 p, float seed) {
  vec3 q = fract(vec3(p.xyx + seed) * vec3(0.1031, 0.1030, 0.0973)); q += dot(q, q.yxz + 33.33);
  return fract((q.xxy + q.yzz) * q.zyx);
}
struct Piece { vec2 uv, ua, ub; mat2 turn; float share; };
#ifdef LOOSE
#define PIECES 3
#define WIDE 1.05
// Six-sided pieces that overlap: each corner of a net of triangles has its own shift and turn.
void pieces(float seed, vec2 ua, vec2 ub, out Piece list[3]) {
  vec2 net = mat2(1.0, 0.0, -0.57735, 1.1547) * vUv / WIDE, at = floor(net), f = fract(net);
  float up = step(1.0, f.x + f.y), s = up * 2.0 - 1.0; vec3 share = vec3((1.0 - f.x - f.y) * -s, s * (up - f.y), s * (up - f.x));
  vec2 corner[3]; corner[0] = at + up; corner[1] = at + vec2(up, 1.0 - up); corner[2] = at + vec2(1.0 - up, up);
  for (int k = 0; k < 3; k++) {
    vec3 luck = dice(corner[k], seed); float a = (luck.z * 2.0 - 1.0) * turnBy, c = cos(a), d = sin(a);
    vec2 middle = mat2(1.0, 0.0, 0.5, 0.866025) * corner[k] * WIDE, shift = luck.xy * (1.0 - keep);
    if (snap.x > 0.0) shift = floor(shift * snap) / snap;
    mat2 turn = mat2(c, d, -d, c);
    list[k] = Piece(turn * (vUv - middle) + middle + shift, turn * ua, turn * ub, turn, share[k]);
  }
}
#else
#define PIECES 1
void pieces(float seed, vec2 ua, vec2 ub, out Piece list[1]) {
  vec2 uv = vUv;
#ifdef ROWS
#ifdef UPRIGHT
  uv = uv.yx;
#endif
  float whole = floor(uv.y), high = uv.y - whole;
  vec4 row = texelFetch(rows, ivec2(int(high * 1024.0), 0), 0);
  vec3 luck = dice(vec2(whole * rowsMany + row.z, 3.0), seed);
  float other = mod(row.z + rowStep * floor(luck.x * rowsMany), rowsMany);
  vec4 there = texelFetch(rows, ivec2(int(other + 0.5), 1), 0);
  uv.y = mix(there.x, there.y, (high - row.x) / (row.y - row.x));
  uv.x += along > 0.0 ? floor(luck.y * 40.0) * along : luck.y;
#ifdef UPRIGHT
  uv = uv.yx;
#endif
#endif
#ifdef TILES
  uv += floor(dice(floor(uv * many - from), seed).xy * many) / many;
#endif
#ifdef DIAMONDS
  vec2 go = floor(dice(floor(vec2(uv.x - uv.y, uv.x + uv.y) * 3.0), seed).xy * 6.0);
  uv += vec2(go.x + go.y, go.y - go.x) / 6.0;
#endif
  list[0] = Piece(uv, ua, ub, mat2(1.0), 1.0);
}
#endif
#endif

void main() {
  bool front = gl_FrontFacing == (upward < 0.0);
  vec3 eye_ = normalize(eye - vPlace), n = normalize(vNormal);
#ifndef LAWN
  if (dot(n, normalize(cross(dFdx(vPlace), dUp(vPlace)))) < -0.2) n = -n;   // the back of something thin
#endif
  vec3 flat_ = n, base = colour, bright = vec3(0.0); float r = rough, m = metal, solid = 1.0;

#ifdef SCAN
  vec3 a = dFdx(vPlace), b = dUp(vPlace); vec2 ua = dFdx(vUv), ub = dUp(vUv);
#ifdef SHUFFLED
  vec3 side = floor(normalize(vNormal) * 1.2 + 0.5); float seed = dot(side, vec3(17.0, 31.0, 53.0)) + 101.0;   // another order on every wall
  Piece list[PIECES]; pieces(seed, ua, ub, list);
  vec3 picked = vec3(0.0), map = vec3(0.0); float all = 0.0, roughly = 0.0;
  float most = 0.0;
  for (int k = 0; k < PIECES; k++) most = max(most, list[k].share);
  for (int k = 0; k < PIECES; k++) {
    float share = pow(max(list[k].share, 0.0) / most, 9.0);   // the nearest piece counts for 1
    if (share < 0.01) continue;
    vec3 one = textureGrad(diffMap, list[k].uv, list[k].ua, list[k].ub).rgb;
    share *= 0.5 + lum(one);                              // what is light goes over what is dark: edges follow the picture
    picked += share * one; all += share;
    vec3 lean = leaning(textureGrad(normalMap, list[k].uv, list[k].ua, list[k].ub).xy);
    lean.xy = lean.xy * list[k].turn;                     // turned back
    map += share * lean;
    if (rough <= 0.0) roughly += share * textureGrad(roughMap, list[k].uv, list[k].ua, list[k].ub).r;
  }
  picked /= all; map /= all;
  if (mown > 0.5) picked *= lawnTone(vPlace.xy).rgb;
  if (rough <= 0.0) r = roughly / all;
  // Wide, faint differences that never come back.
  float broad = cloud(vPlace * 0.6 + seed, 3, 0.5), stain = smoothstep(0.58, 0.8, cloud(vPlace * vec3(1.1, 1.1, 0.6) + seed * 2.0, 4, 0.55));
  base = hueSat(picked) * tint * (0.82 + 0.36 * broad) * mix(vec3(1.0), vec3(0.8, 0.76, 0.7), stain * 0.6);
#else
  base = hueSat(texture(diffMap, vUv).rgb) * tint;
  if (rough <= 0.0) r = texture(roughMap, vUv).r;
  vec3 map = leaning(texture(normalMap, vUv).xy);
#endif
  vec3 bp = cross(b, n), ap = cross(n, a), t = bp * ua.x + ap * ub.x, s = bp * ua.y + ap * ub.y;
  float big = max(dot(t, t), dot(s, s));
  if (big > 0.0) {
    map.xy *= bump;
    n = normalize(mat3(t / sqrt(big), s / sqrt(big), n) * map);
  }
  // Nearer than the picture is sharp: grit on what is mineral, fibres along the grain of wood. grain: 1 when it runs across the picture, 2 when up, see FIBRES in live.py.
  float dot_ = length(fwidth(vPlace)), nearer = 1.0 - smoothstep(0.0010, 0.0034, dot_), nearest = 1.0 - smoothstep(0.0004, 0.0014, dot_), rise_ = 0.0;
  if (nearer > 0.0 && mown < 0.5) {
    if (grain < 2.5) {
#ifdef SHUFFLED
      vec2 along_ = list[0].uv; float top_ = list[0].share;
      for (int k = 1; k < PIECES; k++) if (list[k].share > top_) { top_ = list[k].share; along_ = list[k].uv; }
#else
      vec2 along_ = vUv;
#endif
      if (grain > 1.5) along_ = along_.yx;
      float fibre = textureLod(noiseMap, vec3(along_.x * 14.0, along_.y * 420.0, 3.0) / 32.0, 0.0).r * 2.0 - 1.0, hair = nearest > 0.0 ? textureLod(noiseMap, vec3(along_.x * 40.0, along_.y * 1300.0, 9.0) / 32.0, 0.0).r * 2.0 - 1.0 : 0.0;
      float line_ = 0.6 * fibre * nearer + 0.6 * hair * nearest;
      base *= max(1.0 + 0.75 * line_, 0.3); r = clamp(r - 0.25 * line_, 0.05, 1.0);
    } else {
      float hard_ = smoothstep(0.25, 0.6, r) * (1.0 - 0.7 * m);                    // not on glazed tiles
      float lump = (0.33 * fineNoise(OWN, 130.0, dot_) + 0.17 * fineNoise(OWN + 3.0, 290.0, dot_)) * nearer, grit = nearest > 0.0 ? 0.5 * fineNoise(OWN + 7.0, 640.0, dot_) * nearest : 0.0;
      base *= max(1.0 + hard_ * (0.6 * lump + 0.75 * grit), 0.2); r = clamp(r + 0.3 * hard_ * grit, 0.05, 1.0);
      rise_ = hard_ * (lump + 0.5 * grit);
    }
  }
  n = normalize(n + bent(flat_, rise_, 0.0022) - flat_);    // on the flat of it: a slope from the picture may already look away, and then it glitters
  // Out here: how a height changes is unknown next to a dot that skipped it
#endif
#ifdef PLAIN
  r = clamp(rough - 0.13 + 0.26 * cloud(OWN * 9.0, 4, 0.5), 0.03, 1.0);
  if (bump > 0.0) {
    float size = length(fwidth(vPlace)) * grain;
    n = bent(n, cloud(OWN * grain, 2, 0.5) * bump, 0.0012 * clamp(1.4 - 3.0 * size, 0.0, 1.0));        // gone before a grain is as small as a few dots: then it shimmers
  }
  bright = colour * glow;
  if (glow <= 0.0 && rough > 0.15) {
    float close_ = 1.0 - smoothstep(0.0004, 0.003, length(fwidth(vPlace))), smear = clamp((cloud(OWN * 6.0 + 3.0, 3, 0.65) - 0.5) * 2.0 + 0.5, 0.0, 1.0), used = scratched(OWN, rough);
    if (metal > 0.5) {                                    // drawn or rolled: fine lines along it, dull where hands and damp have been
      float lines_ = close_ > 0.0 ? brushed(OWN, flat_) : 0.5, dull_ = smoothstep(0.48, 0.72, smear);
      base *= (0.8 + 0.4 * lines_) * mix(1.0, 0.78, dull_); r = clamp(r + 0.3 * (lines_ - 0.5) + 0.2 * dull_ + 0.15 * used, 0.05, 1.0);
      n = bent(n, (lines_ - 0.5 - 0.7 * used) * close_, 0.00025);     // the height itself fades: a bump that stops at once is a row of bright dots
    } else if (rough < 0.84 && coat < 0.2) {              // moulded: a fine grain, scuffs that go pale. Rubber more so than hard plastic
      float soft_ = smoothstep(0.55, 0.75, rough), grit = close_ > 0.0 ? cloud(OWN * 650.0, 2, 0.5) : 0.5;
      base = mix(base * (0.8 + 0.32 * smear), vec3(lum(base) * 1.1 + 0.035), 0.2 * soft_ + 0.14 * smoothstep(0.55, 0.9, smear) + 0.4 * used);
      r = clamp(r + 0.24 * (smear - 0.5) + 0.2 * used, 0.08, 1.0); n = bent(n, (grit - 0.5 - 0.5 * used) * clamp(1.4 - 1900.0 * length(fwidth(vPlace)), 0.0, 1.0), 0.0004 + 0.0005 * soft_);
    }
  }
#endif
#ifdef LEAF                                               // a shade of its own between two. LEAF: 1 with veins, 2 a petal, 3 a blade of grass. See leaves() in grow.py
  float own_ = floor(vUv.x), across = (fract(vUv.x) - 0.5) / 0.42, aside = abs(across), up_ = clamp(vUv.y, 0.0, 1.0);   // one thinner than a pixel is read beyond its ends: light below nothing comes out as a white dot
  vec3 luck_ = fract(own_ * vec3(0.6180340, 0.7548777, 0.5698403) + vec3(0.13, 0.0, 0.37));
  float close = clamp(1.3 - 11.0 * length(vec2(length(vec2(dFdx(across), dUp(across))), length(vec2(dFdx(up_), dUp(up_))) * 2.0)), 0.0, 1.0);
  base = mix(colour, under, luck_.x) * (0.82 + 0.36 * luck_.y);
#if LEAF == 1
  float rib = 1.0 - smoothstep(0.02, 0.085, aside), rows_ = abs(fract((up_ - 0.2 * aside + 0.06 * aside * aside) * 8.0 + 0.5 * step(0.0, across)) - 0.5) * 2.0;
  float vein = max(rib, 0.75 * (1.0 - 0.6 * aside) * (1.0 - smoothstep(0.03, 0.2, rows_)));
  float patch_ = close > 0.0 ? cloud(vec3(across * 2.2, up_ * 5.0, own_ * 3.7), 4, 0.6) : 0.5, net = close > 0.0 ? cloud(vec3(across * 11.0, up_ * 26.0, own_ * 1.3), 2, 0.5) : 0.5;
  base *= mix(1.0, 0.68 + 0.42 * patch_ + 0.24 * net, close) * (1.0 - 0.1 * aside);
  base = mix(base, base * vec3(1.55, 1.38, 1.3) + vec3(0.012, 0.016, 0.004), vein * mix(0.25, 0.62, close));
  float old = smoothstep(0.62, 0.95, luck_.z) * smoothstep(0.62, 0.8, patch_ + 0.32 * smoothstep(0.55, 1.0, aside) + 0.28 * smoothstep(0.7, 1.0, up_));     // some turn brown at the edge and the end
  base = mix(base, vec3(1.0, 0.56, 0.24) * (0.05 + 0.9 * lum(base)), 0.8 * old);
  if (!front) base = mix(base, vec3(0.95, 1.05, 0.85) * lum(base), 0.35) * 1.18;                // paler and duller below
  r = clamp(rough * (front ? 0.95 : 1.4) + 0.16 * (net - 0.5) + 0.25 * old + 0.1 * vein, 0.18, 1.0);
  n = bent(n, (front ? -1.0 : 1.0) * vein + 0.5 * patch_, 0.0007 * close);
#elif LEAF == 2
  float streak = cloud(vec3(across * 7.0, up_ * 1.3, own_ * 2.1), 3, 0.6);
  base *= mix(1.0, 0.72 + 0.56 * streak, close) * mix(vec3(0.62, 0.68, 0.5), vec3(1.0), smoothstep(0.0, 0.32, up_)) * (0.94 + 0.12 * up_);
  n = bent(n, streak, 0.0006 * close);
#else
  base *= (1.0 + 0.22 * close * sin(across * 16.0)) * (0.72 + 0.42 * up_);
  base = mix(base, base * vec3(2.0, 1.35, 1.1), smoothstep(0.72, 1.0, up_) * step(0.6, luck_.z) * 0.8);  // dry ends
#endif
#endif
#ifdef LAWN
  base = hueSat(vGrass) * tint * lawnTone(vPlace.xy).rgb; r = 0.6;
#endif
#ifdef PAINT
  float fine = cloud(OWN * 26.0, 6, 0.7), large = cloud(OWN * 3.0, 4, 0.5);
  float chip = smoothstep(0.88 - 0.26 * wear, 0.92 - 0.26 * wear, fine + 0.34 * vEdge);
  base = mix(mix(colour * 0.72, min(colour * 1.12 + 0.01, 1.0), large), under, chip);
  m = chip * underMetal;
  r = clamp(rough - 0.1 + 0.3 * smoothstep(0.3, 0.7, large), 0.05, 1.0);
  n = bent(n, -chip, 0.0004);
  if (coat < 0.2) {                                       // brushed or sprayed on: not quite even, faded in places, scratched, dirty round the chips
    float close_ = 1.0 - smoothstep(0.0004, 0.003, length(fwidth(vPlace))), used = scratched(OWN, 0.4 + 0.5 * wear) * (1.0 - chip), pale = smoothstep(0.42, 0.75, cloud(OWN * 1.7 + 9.0, 4, 0.6));
    base = mix(base, vec3(lum(base)) * 1.1 + 0.015, 0.28 * pale * (1.0 - chip)); base *= 1.0 - 0.3 * smoothstep(0.855 - 0.26 * wear, 0.885 - 0.26 * wear, fine + 0.34 * vEdge) * (1.0 - chip);
    base = mix(base, base * 1.25 + 0.03, 0.6 * used); r = clamp(r + 0.12 * pale + 0.2 * used, 0.05, 1.0);
    float skin_ = close_ > 0.0 ? cloud(OWN * 170.0, 2, 0.5) - 0.5 : 0.0; n = bent(n, (skin_ - 0.4 * used) * close_, 0.0009);
  }
#endif
#if defined(PLAIN) || defined(PAINT)
#ifndef MOVES
  if (glow <= 0.0 && coat < 0.2 && grime <= 0.0 && age <= 0.0 && (flat_.z > 0.1 || vPlace.z < 0.73 || vEdge > 0.01)) {     // nothing to work out elsewhere
    // Years of use: dust lies on top, less where rain gets at it; dirt splashes up from the ground; edges are rubbed.
    float up_ = max(flat_.z, 0.0), some_ = clamp((cloud(vPlace * 8.0 + 4.0, 3, 0.6) - 0.5) * 2.4 + 0.5, 0.0, 1.0), specks = cloud(vPlace * 90.0, 2, 0.6);
    float rub = vEdge > 0.01 ? vEdge * smoothstep(0.35, 0.65, cloud(OWN * 14.0 + 2.0, 2, 0.6)) : 0.0;
#ifdef PLAIN
    base = mix(base, base * 1.3 + 0.045, 0.45 * rub); r = mix(r, metal > 0.5 ? r * 0.65 : min(r + 0.15, 1.0), 0.6 * rub);
#endif
    float dust = up_ * up_ * mix(0.42, 0.2, vOut) * (0.35 + 0.65 * some_) * (0.7 + 0.6 * specks) * (1.0 - 0.6 * rub);
    float low_ = (1.0 - up_) * smoothstep(0.42, 0.0, vPlace.z + 0.3 * (1.0 - some_)) * mix(0.5, 0.8, vOut) * (0.6 + 0.8 * specks);
    base = mix(mix(base, vec3(0.36, 0.33, 0.285), dust), vec3(0.17, 0.13, 0.09), clamp(low_, 0.0, 0.8));
    float film_ = clamp(dust + low_, 0.0, 1.0); r = mix(r, 0.92, min(film_ * 1.5, 1.0)); m *= 1.0 - film_;
  }
#endif
#endif
#ifdef BOARD
  base = mix(vec3(0.25, 0.145, 0.07), vec3(0.47, 0.31, 0.17), cloud(OWN * 7.0, 7, 0.65)) * shade;
  float ribs = 0.5 + 0.5 * sin(vUv.x * 45.0 * 20.0);
  n = bent(n, ribs * clamp(1.0 - fwidth(vUv.x) * 600.0, 0.0, 1.0), 0.0001);
  r = 0.85;
#endif
#ifdef ART
  vec4 drawn = texture(diffMap, vUv);
  base = drawn.rgb; bright = base * glow;
#endif
#ifdef WORN
  // All of it in pictures: its colours, what of it shines, and how rough and how much of a metal it is.
  vec4 surface_ = texture(roughMap, vUv);
  base = texture(diffMap, vUv).rgb; r = clamp(surface_.g, 0.05, 1.0); m = surface_.b; bright = texture(normalMap, vUv).rgb * glow;
#else
  if (lamp >= 0) { bright *= shining[lamp].rgb; base = mix(vec3(0.62, 0.61, 0.57), base, step(1e-7, shining[lamp].g)); } else bright *= glowPart;

#endif
  vec3 hue = tint; float cover = 0.0;
#ifdef MOVES
  if (dyed > 0.5) {
#if defined(GLASS)
    hue = under; cover = 0.9;
#elif defined(ART)
    base = dyed > 1.5 ? mix(base, under * clamp(0.75 + 8.0 * lum(base), 0.75, 1.25), 1.0 - smoothstep(0.05, 0.16, lum(base))) : base * under * 1.2;
#else
    base = under;
#endif
  }
#endif

  float coat_ = coat;
  // what the road leaves on a car: mud from below, dust from above; and what years do to its paint
  float muddy = 0.0;
  if (grime > 0.0 || age > 0.0) {
    float low_ = vPlace.z, up_ = max(flat_.z, 0.0), broad_ = cloud(vPlace * vec3(5.0, 5.0, 3.0), 4, 0.55), fine_ = cloud(vPlace * 38.0, 3, 0.6);
    float runs = cloud(vec3(vPlace.xy * 22.0, vPlace.z * 1.3), 3, 0.5);
    float faded = age * (0.3 + 0.7 * up_);
    base = mix(base, vec3(lum(base) * 1.05 + 0.02), 0.32 * faded); r = mix(r, max(r, 0.42), faded); coat_ *= 1.0 - 0.75 * faded;
    if (coat > 0.9 || wear > 0.6) {
      float eaten = smoothstep(0.0, 0.05, cloud(OWN * 9.0, 5, 0.65) + 0.13 * smoothstep(0.6, 0.25, low_) - (0.86 - 0.15 * age)) * step(0.01, age);
      base = mix(base, vec3(0.19, 0.07, 0.024) * (0.5 + 1.0 * fine_), eaten); r = mix(r, 0.88, eaten); m *= 1.0 - eaten; coat_ *= 1.0 - eaten; n = bent(n, -eaten, 0.0003);
    }
    float spray = smoothstep(0.1, 0.95, (0.8 - low_) * 1.15 + (broad_ - 0.5) * 1.3) * grime;
    muddy = clamp(spray * (0.3 + 0.95 * smoothstep(0.35, 0.62, fine_)) + grime * (0.16 + 0.32 * up_) * smoothstep(0.2, 0.75, broad_) * (0.5 + runs), 0.0, 0.93);
    base = mix(base, mix(vec3(0.31, 0.245, 0.18), vec3(0.19, 0.145, 0.1), fine_), muddy); r = mix(r, 0.93, muddy); m *= 1.0 - muddy; coat_ *= 1.0 - muddy;
  }

  float rained = -1.0;                                    // how much rain gets here, once it is known
#ifndef GLASS
  if (wet > 0.0 && vOut > 0.5) {                          // rained on: darker and smooth, with puddles where the ground is low
    float up_ = max(flat_.z, 0.0), open_ = rainOn(vPlace, flat_), soak = wet * (0.45 + 0.55 * up_) * (1.0 - m) * mix(0.2, 1.0, open_); rained = open_;      // little of it under a roof
    base *= mix(1.0, 0.62, soak * smoothstep(0.15, 0.5, r)); 
#ifdef LAWN
    r = mix(r, min(r, 0.48), soak);
#else
    r = mix(r, min(r, 0.2 + 0.3 * r), soak * 0.85);
    n = normalize(mix(n, flat_, 0.45 * soak * up_));      // water fills the small hollows
#endif
#if !defined(LEAF) && !defined(LAWN)
    if (flat_.z > 0.97 && open_ > 0.0 && mown < 0.5) {
      // the harder it rains, the higher the water stands: more puddles, and larger ones
      float raised = smoothstep(0.1, 0.14, vPlace.z);       // on things it is thinner, in smaller patches
      float full = mix(-0.055, 0.085, rainNow), pool = smoothstep(0.51 - 0.05 * raised - full, 0.545 - full, cloud(vec3(vPlace.xy * mix(0.55, 4.0, raised), 21.0), 4, 0.5) + 0.05 * (cloud(vec3(vPlace.xy * 9.0, 2.0), 3, 0.6) - 0.5)) * smoothstep(0.35, 0.6, wet) * open_ * mix(1.0, 0.7 * smoothstep(0.8, 0.6, r), raised);
      if (pool > 0.0) {
        vec3 still = flat_;
        if (rainNow > 0.0) for (int k = 0; k < 2; k++) {  // rings where drops fall
          vec2 p = vPlace.xy * 7.0 + float(k) * 3.7, c_ = floor(p); float own = hash(vec3(c_, float(k))), t = fract(moment * 1.3 + own); vec2 off = fract(p) - 0.3 - 0.4 * vec2(hash(vec3(c_, 5.0)), hash(vec3(c_, 8.0)));
          float far_ = length(off); still.xy += normalize(off + 1e-4) * sin((far_ - t * 0.45) * 55.0) * exp(-abs(far_ - t * 0.45) * 22.0) * (1.0 - t) * 0.22 * step(own, 0.15 + rainNow);
        }
        base *= 1.0 - 0.6 * pool; r = mix(r, 0.05, pool); n = normalize(mix(n, normalize(still), pool));
      }
    }
    if (rainNow > 0.0 && flat_.z > 0.5 && open_ > 0.0) {      // and small splashes where drops land
      float dot_ = length(fwidth(vPlace)), all2 = 0.0;
      if (dot_ < 0.02) for (int k = 0; k < 2; k++) {
        vec2 p = vPlace.xy * 9.0 + float(k) * 5.3, c_ = floor(p); float t = moment * 2.8 + hash(vec3(c_, float(k) + 2.0)), turn_ = floor(t); t -= turn_;
        float far_ = length(fract(p) - 0.25 - 0.5 * vec2(hash(vec3(c_, turn_)), hash(vec3(c_, turn_ + 40.0)))) / 9.0, wide = 0.0014 + dot_ * 0.7, off = (far_ - 0.001 - 0.011 * t) / wide;
        all2 += exp(-off * off) * (1.0 - t) * (1.0 - t) * min(0.002 / wide, 1.0) * step(1.0 - 0.15 - 0.75 * rainNow, hash(vec3(c_, turn_ + 7.0)));
      }
      base = mix(base, vec3(0.62), min(all2, 1.0) * (0.15 + 0.25 * rainNow) * open_);
    }
#endif
  }
#endif

#if !defined(LAWN) && !defined(MOVES)
  // Drops on what is smooth: not on what soaks it up.
  float drops = 0.0, open_ = 0.0;
#ifdef GLASS
  if (wet > 0.05) {
    drops = watered(n, flat_, min(wet * 1.4, 1.0) * (vOut > 0.5 ? rainOn(vPlace, flat_) : rainAt(vPlace, flat_)));
#else
  if (wet > 0.05 && vOut > 0.5) {
#ifdef LEAF
    float slick = 0.8;
#else
    float slick = max(smoothstep(0.7, 0.5, r), 0.9 * m) * (flat_.z > 0.5 ? smoothstep(0.03, 0.07, vPlace.z) : 1.0);      // not on the ground: it soaks in there
#endif
    if (slick > 0.0) { open_ = 0.35 + 0.65 * (rained < 0.0 ? rainOn(vPlace, flat_) : rained); drops = watered(n, flat_, slick * min(wet * 1.4, 1.0) * (open_ - 0.35) / 0.65); }
#endif
    r = mix(r, 0.04, drops); base *= 1.0 - 0.22 * drops * (1.0 - m);
  }
#endif

  // Where the surface turns a lot within one pixel, it reflects a wide piece of the room,
  // not one point of it: without this, thin and round shiny things sparkle as you move.
  vec3 tx = dFdx(n), ty = dUp(n), fx = dFdx(flat_), fy = dUp(flat_);
  float bend = min(0.5 * (dot(tx, tx) + dot(ty, ty)), 0.25), curve = min(0.5 * (dot(fx, fx) + dot(fy, fy)), 0.25);
  r = sqrt(sqrt(min(r * r * r * r + bend, 1.0)));
  float ao = aoOn > 0.5 ? texture(aoMap, gl_FragCoord.xy / screen).r : 1.0;
  float facing = max(dot(n, eye_), 0.02);
  findKnown();
  tiny = aoOn < 0.5;                              // in a reflection
  vec3 around_ = max(vLight, 0.0);
  float lost_ = 0.0;                              // window light that something stands in the way of
#if !defined(LAWN) && !defined(MOVES)
  float pane_ = pow(texture(shadeMap, vShade).r, 1.4);
  around_ += max(vPane, 0.0) * pane_;              // what comes straight in at windows, see panes.py
  lost_ = lum(max(vPane, 0.0)) * (1.0 - pane_);
#endif
  for (int k = 0; k < 2; k++) {
    vec3 in_ = vPlace + flat_ * 0.05, off_ = max(backLow[k].xyz - in_, in_ - backHigh[k].xyz);
    if (back[k].r > 0.0 && max(off_.x, max(off_.y, off_.z)) < 0.0) around_ += back[k].rgb * (1.0 - vOut);
  }
  vec3 soft = around_;
  // The stored light knows nothing of the small bumps: ask the room which way it comes from.
  if (roomReady > 0.5) {
    findZone();
    soft *= clamp((lum(zoneLit(n, roomLevels, false)) + 0.15) / (lum(zoneLit(flat_, roomLevels, false)) + 0.15), 0.7, 1.35);
  }
  soft *= ao;
#if defined(LEAF) || defined(LAWN)
  float shiny = 0.018;                                    // only a little: they never all lie flat
#else
  float shiny = 0.04;
#endif
#if defined(LAWN)
  float calm = 0.05;                                      // blades hide each other and point every way: seen flat over a lawn there is no white shine
#elif defined(LEAF)
  float calm = 0.55;
#elif defined(SHUFFLED)
  float calm = mown > 0.5 ? 0.1 : 1.0;                    // the picture of grass below them
#else
  float calm = 1.0;
#endif
  vec3 f0 = mix(vec3(shiny), base, m), dull = base * (1.0 - m), straight = vec3(0.0), sparkle = vec3(0.0); float full_ = lum(around_);
#ifndef GLASS
  straight = bulbsHere(n, flat_, eye_, f0, r, facing, full_, sparkle);
  soft += straight; full_ += lum(straight);
#endif
  float near = 1.0;
  near = groundShade(flat_);
  soft *= near;
  vec3 result = dull * soft + sparkle;
#if !defined(LAWN) && !defined(MOVES) && !defined(GLASS)
  if (drops > 0.0) {                                      // the sky in a drop: a bright spot above, a paler lower rim
    float glint = smoothstep(0.93, 0.985, dot(n, normalize(flat_ + vec3(-0.28, 0.2, 0.4)))), rim = smoothstep(0.12, 0.3, 1.0 - dot(n, flat_)) * smoothstep(0.1, -0.3, dot(n - flat_, vec3(-0.5, 0.4, 0.75)));
    result += drops * open_ * exp(mix(log(usualLight), log(usualOut), vOut)) * (0.55 * glint + 0.1 * rim);
  }
#endif

  float nl = dot(n, -sunWay);
  if (nl > 0.0 && dot(flat_, -sunWay) > 0.0) {
    float lit = SUN(sunShared(flat_)) * nl * smoothstep(0.02, 0.2, dot(flat_, -sunWay));   // almost edge-on light is only grain
    vec3 h = normalize(eye_ - sunWay); float nh = max(dot(n, h), 0.0), al = max(r * r, 0.004), a2 = al * al;
    float d = nh * nh * (a2 - 1.0) + 1.0, k = al * 0.5;
    float spec = a2 / (3.14159 * d * d) * 0.25 / ((nl * (1.0 - k) + k) * (facing * (1.0 - k) + k));
    vec3 fres = f0 + (1.0 - f0) * edgeOn(dot(h, eye_));
    result += sunColour * mix(1.0 + 2.0 * wet, outPart, vOut) * lit * (dull / 3.14159 + min(spec, 40.0) * calm * fres);
  }
#ifdef LEAF
  else if (nl < 0.0) result += sunColour * mix(1.0, outPart, vOut) * SUN(sunlight(-flat_)) * -nl * through * dull * vec3(1.25, 1.15, 0.6) / 3.14159;      // it shines through from behind
#endif
  if (roomReady > 0.5) {
    vec2 k = shineOf(r, facing);
    float most_ = max(exp(mix(log(usualLight), log(usualOut), vOut)), 1e-6);
    // A shadow darkens what shines in metal too, or a sink has none: rough ones most, a mirror not at all.
    float shut_ = mix(1.0, pow(full_ / max(full_ + lost_, 1e-6), 0.8), smoothstep(0.08, 0.3, r));
    float local = clamp(pow((full_ + lost_) / most_, 0.9), 0.04, 1.5) * max(shut_, 0.04) * most_ * mix(ao, 1.0, 0.3) * mix(1.0, 0.5, smoothstep(0.35, 0.8, r)) * near;
    result += mirrored(reflect(-eye_, n), r) * (f0 * k.x + k.y) * local * calm;
    if (coat_ > 0.0) {
      float f = 0.04 + 0.96 * edgeOn(dot(flat_, eye_));
      result += mirrored(reflect(-eye_, flat_), sqrt(sqrt(curve + 1e-7))) * f * coat_ * local;
    }
  }
#ifdef GLASS
  float f = 0.04 + 0.96 * edgeOn(dot(n, eye_)); f = 2.0 * f / (1.0 + f);     // both of its sides mirror
  float film = max(dirt * smoothstep(0.45, 0.8, cloud(OWN * 5.0, 6, 0.5)), min(rough * 0.9, 0.7)); film = max(film, cover);
  film = max(film, 0.8 * muddy);
#ifndef MOVES
  float lens_ = drops * (0.1 + 0.5 * smoothstep(0.05, 0.3, 1.0 - dot(n, flat_)));       // a drop is a lens: the sky is in its lower half, and its rim is dark
#endif
#ifdef THROUGH
  result_ = vec4(mix(vec3(1.0), hue, smoothstep(0.0, 0.3, facing) * 0.9 + 0.1) * (1.0 - f) * (1.0 - film), 1.0);
#ifndef MOVES
  result_.rgb *= 1.0 - lens_;
#endif   // what is behind, coloured
  return;
#endif
  result = roomReady > 0.5 ? mirrored(reflect(-eye_, n), sqrt(sqrt(min(rough * rough * rough * rough + bend, 1.0)))) * f * cubeHere : vec3(0.0);
  float flat2 = 1.0 - dot(n, flat_), share = paneShare * step(paneLow.w, abs(dot(flat_, pane.xyz))) * step(abs(dot(pane.xyz, vPlace) - pane.w), paneHigh.w) * (1.0 - smoothstep(0.002, 0.02, flat2)) * (1.0 - smoothstep(0.08, 0.25, rough));
  if (share > 0.0 && all(greaterThan(vPlace, paneLow.xyz - 0.02)) && all(lessThan(vPlace, paneHigh.xyz + 0.02))) {
    // What is some metres away that way, as the eye behind the glass sees it. On flat glass how far makes no difference; curved glass looks a little aside.
    vec4 at_ = vec4(vPlace, 1.0); vec3 even_ = normalize(vec3(dot(paneCurve[0], at_), dot(paneCurve[1], at_), dot(paneCurve[2], at_)));       // without the small waves of the model, see curved in room.cpp
    vec4 seen_ = paneSees * vec4(vPlace + reflect(-eye_, even_) * 3.0, 1.0); vec2 there = seen_.xy / max(seen_.w, 1e-3);
    vec2 inside_ = smoothstep(vec2(1.0), vec2(0.94), abs(there));                    // beyond its edge there is no picture
    share *= paneHigh.w < 0.05 ? step(max(abs(there.x), abs(there.y)), 1.0) : inside_.x * inside_.y;
    result = mix(result, textureLod(mirrorMap, there * vec2(0.5, -0.5) + 0.5, 0.0).rgb * f, share);
  }
  vec3 glint; vec3 thrown = beamsHere(n, flat_, eye_, r, facing, glint);
  result += glint;
  result += mix(vec3(0.55, 0.52, 0.46), hue, max(step(0.01, rough), cover)) * (soft + 0.1 * thrown) * film;     // a thin film throws little straight back
#ifndef MOVES
  result += lens_ * usualOut * mix(0.06, 0.75, smoothstep(0.15, -0.35, n.z - flat_.z)) * vec3(0.92, 0.97, 1.0);
#endif
#endif
#ifdef GLASS
  result_ = vec4(min(result + bright, 400.0), solid);
#else
  result_ = vec4(seen(min(result + bright, 400.0)), solid);
#endif
}