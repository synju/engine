#version 450
#extension GL_GOOGLE_include_directive : require
// Fog and rain. Fog is plain arithmetic, as in Quake 3: how much of it lies between the eye and what is seen,
// 1 - exp(-density * length), here with less of it higher up and none inside the rooms.
#define NOISE set = 2, binding = 0
#define FLAT_NOISE
#include "common.glsl"
#include "lens.glsl"
#define ZONES 9
layout(set = 2, binding = 1) uniform sampler2D from;
layout(set = 2, binding = 2) uniform sampler2D depth;
layout(set = 2, binding = 3) uniform sampler2D groundMap;
layout(std140, set = 3, binding = 0) uniform Here {
  Lens lens; vec3 shine; float fog; vec3 glare; float high; vec3 sunWay; float banks; float rain, moment, exposure; int roomMany;
  vec4 roomLow[ZONES], roomHigh[ZONES], roomVoid[4], lampSpot[6], lampShine[6]; vec4 groundBox; int lampMany; float fallen; vec2 lean;
};
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
// How much fog lies along the way from t0 to t1.
float laid(float z, float up, float t0, float t1) {
  if (t1 <= t0) return 0.0;
  float a = exp(-max(z + up * t0, 0.0) / high), b = exp(-max(z + up * t1, 0.0) / high), k = up * (t1 - t0) / high;
  return fog * (t1 - t0) * (abs(k) < 0.01 ? 0.5 * (a + b) : (a - b) / k);
}
// How low rain falls there: the highest thing over that spot, from the picture of the plot from above (cover in fast/coarse.c).
float rainTop(vec2 p) {
  vec2 q = (p - groundBox.xy) * groundBox.zw;
  return any(lessThan(q, vec2(0.0))) || any(greaterThan(q, vec2(1.0))) ? -1.0 : textureLod(groundMap, q, 0.0).g * 12.75;
}
#define VOIDS 4
float inVoid(vec2 p) {
  float most = -1000.0;
  for (int k = 0; k < VOIDS; k++) { vec2 a = p - roomVoid[k].xy, b = roomVoid[k].zw - p; most = max(most, min(min(a.x, a.y), min(b.x, b.y))); }
  return most;
}
bool indoors(vec3 p) {
  if (inVoid(p.xy) > 0.1) return false;
  for (int k = 0; k < ZONES; k++) { if (k >= roomMany - 1) break; if (all(greaterThan(p, roomLow[k].xyz - 0.1)) && all(lessThan(p, roomHigh[k].xyz + vec3(0.1, 0.1, 0.0)))) return true; }
  return false;
}
void main() {
  vec4 was = textureLod(from, at, 0.0); float z = textureLod(depth, at, 0.0).r, long1 = length(wayOf(lens, at));
  vec3 eye = lens.eye.xyz, d = wayOf(lens, at) / long1; float far = z < 1e-6 ? 90.0 : min(long1 * lens.eye.w / z, 90.0);
  float thick = laid(eye.z, d.z, 0.0, far), start = 0.0;
  for (int k = 0; k < ZONES; k++) {               // none of it inside the rooms
    if (k >= roomMany - 1) break;
    vec3 a = (roomLow[k].xyz - 0.1 - eye) / d, b = (roomHigh[k].xyz + vec3(0.1, 0.1, 0.0) - eye) / d, lo = min(a, b), hi = max(a, b);
    float t0 = max(max(max(lo.x, lo.y), lo.z), 0.0), t1 = min(min(min(hi.x, hi.y), hi.z), far);
    if (t1 <= t0) continue;
    thick -= laid(eye.z, d.z, t0, t1); if (t0 <= 0.0) start = t1;
    for (int m = 0; m < VOIDS; m++) {             // but in the notch of an L there is
      vec2 e = (roomVoid[m].xy + 0.1 - eye.xy) / d.xy, f = (roomVoid[m].zw - 0.1 - eye.xy) / d.xy, in_ = min(e, f), out_ = max(e, f);
      float v0 = max(max(in_.x, in_.y), t0), v1 = min(min(out_.x, out_.y), t1);
      if (roomVoid[m].x < roomVoid[m].z && v1 > v0) { thick += laid(eye.z, d.z, v0, v1); if (t0 <= 0.0) start = min(start, v0); }
    }
  }
  float turn = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))));
  if (banks > 0.0 && start < far) {               // patches low over the ground, that drift
    float t0 = start, t1 = min(far, 45.0);
    if (d.z < -0.001) t0 = max(t0, (2.6 - eye.z) / d.z); else if (d.z > 0.001) t1 = min(t1, (2.6 - eye.z) / d.z);
    if (eye.z > 2.6 && d.z >= 0.0) t1 = t0;
    float len = (t1 - t0) / 22.0;
    if (len > 0.0) for (int k = 0; k < 22; k++) {
      vec3 p = eye + d * (t0 + (float(k) + turn) * len);
      if (indoors(p)) continue;
      float much = smoothstep(0.46, 0.68, cloud(vec3(p.xy * 0.16 + moment * vec2(0.021, 0.013), p.z * 0.35 + moment * 0.012), 3, 0.5));
      thick += banks * 0.42 * much * exp(-max(p.z, 0.0) / 0.75) * len;
    }
  }
  thick = max(thick, 0.0);
  float left = exp(-thick) * 2.0;                 // a pixel on an edge holds some of what is behind, with the fog before that
  for (int k = 0; k < 4; k++) {
    vec2 to = k == 0 ? vec2(1.0, 0.0) : k == 1 ? vec2(-1.0, 0.0) : k == 2 ? vec2(0.0, 1.0) : vec2(0.0, -1.0);
    float zn = textureLod(depth, at + to / vec2(textureSize(depth, 0)), 0.0).r, farn = zn < 1e-6 ? 90.0 : min(long1 * lens.eye.w / zn, 90.0);
    left += 0.5 * exp(-max(thick + (farn > far ? laid(eye.z, d.z, far, farn) : -laid(eye.z, d.z, farn, far)), 0.0));
  }
  left *= 0.25;
  float sunny = pow(max(dot(d, -sunWay), 0.0), 8.0);
  vec3 c = was.rgb * left + (shine + glare * sunny) * (1.0 - left);
  float air = thick / max(far - start, 0.1);
  for (int k = 0; k < 6; k++) {       // the air round a lamp shines
    if (k >= lampMany || air < 1e-5) break;
    vec3 to = lampSpot[k].xyz - eye; float b = dot(to, d), off = sqrt(max(dot(to, to) - b * b, 0.0025));
    c += lampShine[k].rgb * air * (atan((far - b) / off) - atan((start - b) / off)) / off * 0.0796 * exp(-air * max(min(b, far), 0.0));
  }
  if (rain > 0.0) {
    // Twelve curtains of it around the eye, each further away and finer. A drop is a thin streak as long as it falls while one looks: the harder it rains, the more, larger and faster they are.
    vec2 to_ = d.xy + lean * d.z;                 // seen along with the slant: there it falls straight down
    float side = max(length(to_), 0.03), dot_ = length(fwidth(d)), many_ = 0.0, rare = 1.0 - mix(0.09, 0.85, rain); vec3 light_ = vec3(0.0);
    for (int k = 0; k < 12; k++) {
      float r = 0.8 * pow(1.36, float(k)), across = 0.013 * pow(1.2, float(k)), t = r / side, u = atan(to_.y, to_.x) * r / across, cell = floor(u);
      float own = hash(vec3(cell, float(k) * 17.0, 3.0)); t *= 0.84 + 0.32 * hash(vec3(cell, float(k) * 7.0, 11.0));
      if (t > far) continue;
      vec3 p = eye + d * t;
      if (p.z < 0.0 || p.z > 16.0 || p.z < rainTop(p.xy)) continue;
      float gap = 0.24 + 0.16 * own, y = (p.z + fallen * (1.0 + 0.25 * own)) / gap + own * 7.0, drop = floor(y), f = fract(y) * gap;
      float luck = (hash(vec3(cell, drop, float(k) + 0.5)) - rare) / (1.0 - rare); if (luck < 0.0) continue;
      float size = mix(0.00026, 0.00045, rain) * (0.7 + 0.6 * luck), off = (fract(u) - 0.3 - 0.4 * hash(vec3(cell, drop, 9.0))) * across, wide = size + dot_ * t * 0.4, long2 = mix(0.028, 0.12, rain) * (0.6 + 0.7 * luck);
      float much = exp(-off * off / (wide * wide)) * min(size * 1.7 / wide, 1.0) * smoothstep(0.0, long2 * 0.2, f) * smoothstep(long2, long2 * 0.4, f) * (0.35 + 0.65 * luck) * smoothstep(0.7, 2.4, t);
      if (much < 0.003) continue;
      vec3 lit = shine * 1.25;
      for (int n = 0; n < 6; n++) { if (n >= lampMany) break; vec3 to = lampSpot[n].xyz - p; lit += lampShine[n].rgb * 0.16 / (dot(to, to) + 0.05); }      // near a lamp it glitters
      light_ += lit * much; many_ += much;
    }
    if (many_ > 0.0) c = mix(c, max(light_ / many_, c * 1.08), min(many_, 1.0) * mix(0.62, 0.42, rain));
  }
  result = vec4(c, was.a);
}
