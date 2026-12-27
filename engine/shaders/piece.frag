#version 450
#extension GL_GOOGLE_include_directive : require
// What a machine is made of, in a studio with four lamps. Paint, metal and wear are the formulas of the asset library's
// droid_looks.py and body.py, in centimetres from the middle of the bone.
#define NOISE set = 2, binding = 0
#include "common.glsl"
layout(set = 2, binding = 1) uniform sampler2D creased;
layout(set = 2, binding = 2) uniform sampler2D dots;
layout(set = 2, binding = 3) uniform sampler2D dark[4];     // how near what each lamp sees is
struct Lamp { mat4 view; vec4 at, light, how; };            // how: half its width in m, 1 / how wide its picture is one metre away, how near it starts
layout(set = 3, binding = 0) uniform Room { vec4 eye; vec2 screen; float squeeze, spare; Lamp lamps[4]; };
layout(set = 3, binding = 1) uniform Matter { vec4 tone, edge, wears, lit, rows; };       // tone.w: kind; edge.w: rough; wears: wear, seed, glow, brushed or broad; lit: a screen's corner and size; rows: across, down, which frame, how new
layout(location = 0) in vec3 own;
layout(location = 1) in vec3 at;
layout(location = 2) centroid in vec3 way;
layout(location = 3) centroid in vec3 use;
layout(location = 4) flat in mat3 turned;           // how its bone is turned
layout(location = 0) out vec4 result;
const int COAT = 0, METAL = 1, DARK = 2, RUBBER = 3, PLAIN = 4, GLOW = 5, SHINY = 6, SCREEN = 7, GLASS = 8, PLASTIC = 9;

float over(float x, float low, float high) { return smoothstep(0.0, 1.0, clamp((x - low) / (high - low), 0.0, 1.0)); }

// How high grainy plastic stands there. Its slope is taken over a quarter of a grain, or the steps of the noise would show.
float grainAt(vec3 p) { return cloud(p * 11.0, 3, 0.62) + 0.25 * noise(p * 23.0 + 4.0); }

// How much of a lamp is seen from there: first how far away what is in between stands, then as wide as that makes its shadow.
float seesLamp(int k, vec3 n, float turn) {
  Lamp l = lamps[k]; vec3 p = at + n * 0.0006;
  vec4 c = l.view * vec4(p, 1.0); vec2 uv = vec2(c.x, -c.y) / c.w * 0.5 + 0.5;
  float far = c.w, each = l.how.y / far, wide = l.how.x * 0.30 / far * each, sum = 0.0, many = 0.0, lean = 0.0006;
  for (int i = 0; i < 12; i++) {
    float r = sqrt((float(i) + 0.5) / 12.0), a = float(i) * 2.399963 + turn;
    float d = l.how.z / max(textureLod(dark[k], uv + r * wide * vec2(cos(a), sin(a)), 0.0).r, 1e-6);
    if (d < far - lean) { sum += d; many += 1.0; }
  }
  if (many < 0.5) return 1.0;
  float d = sum / many; wide = max(l.how.x * (far - d) / d, 0.0007) * each; sum = 0.0;
  for (int i = 0; i < 28; i++) {
    float r = sqrt((float(i) + 0.5) / 28.0), a = float(i) * 2.399963 + turn;
    float there = l.how.z / max(textureLod(dark[k], uv + r * wide * vec2(cos(a), sin(a)), 0.0).r, 1e-6);
    sum += clamp((there - far + lean + r * wide / each * 0.6) / 0.0008, 0.0, 1.0);
  }
  return sum / 28.0;
}

// What a shiny thing mirrors: a grey studio with two long soft lights and a dark floor.
vec3 studio(vec3 d, float rough) {
  float soft = 0.06 + rough * 0.9;
  vec3 c = mix(vec3(0.055, 0.053, 0.05), vec3(0.30, 0.31, 0.33), smoothstep(-0.25 - soft, 0.55 + soft, d.z));
  float a = atan(d.y, d.x), one = abs(mod(a + 2.45 + 3.14159, 6.28318) - 3.14159), two = abs(mod(a + 0.35 + 3.14159, 6.28318) - 3.14159);
  float tall = smoothstep(-0.35 - soft, -0.35 + soft, d.z) * (1.0 - smoothstep(0.75 - soft * 0.5, 0.75 + soft * 0.5, d.z));
  c += tall / (1.0 + 2.5 * rough) * (vec3(1.5, 1.6, 1.75) * (1.0 - smoothstep(0.22 - soft * 0.3, 0.22 + soft, one)) + vec3(1.7, 1.6, 1.45) * (1.0 - smoothstep(0.16 - soft * 0.3, 0.16 + soft, two)));
  return c;
}

void main() {
  int kind = int(tone.w + 0.5);
  vec3 n = normalize(way), eyeWay = normalize(eye.xyz - at), flat_ = cross(dFdx(at), dFdy(at));
  if (dot(flat_, eyeWay) < 0.0) flat_ = -flat_;
  if (dot(n, flat_) < 0.0 && dot(n, eyeWay) < 0.0) n = -n;                       // the inside of a thin one
  vec3 cm = own * 100.0, p = cm + wears.y * vec3(31.7, 17.3, 23.9), up = n;
  float open = texture(creased, gl_FragCoord.xy / screen).r, wear = wears.x, fine_ = use.y, wide_ = use.x;
  vec3 colour = tone.rgb, glow = vec3(0.0); float rough = edge.w, metal = 0.0, coat = 0.0, coatRough = 0.3, height = 0.0, dirt = 0.0, dust = 0.0;

  if (kind == COAT) {
    float broad = cloud(p * 0.35, 4, 0.55), fine = cloud(p * 4.0, 7, 0.7);
    colour *= mix(0.93, 1.05, over(broad, 0.3, 0.7));
    colour = mix(colour, edge.rgb, over(wears.w > 0.5 ? wide_ : fine_, 0.10, 0.55));
    float field = fine_ * 0.75 + fine + cloud(p * 0.8, 5, 0.6) * 0.8, chip = over(field - (1.72 - 0.30 * wear), 0.0, 0.03);
    colour = mix(colour, vec3(0.10, 0.09, 0.085), chip);
    height = (1.0 - chip + 0.10 * cloud(p * 9.0, 4, 0.5)) * 0.35 * 0.02;
    rough = 0.34 + 0.16 * fine; coat = 0.25; dirt = 0.55; dust = 0.05;
  } else if (kind == METAL) {
    float lines = wears.w > 0.5 ? cloud(p * vec3(6.0, 6.0, 80.0), 5, 0.6) : cloud(p * 14.0, 5, 0.7), spots = cloud(p * 1.4, 7, 0.68);
    colour = mix(tone.rgb, 0.55 * tone.rgb, over(spots, 0.3, 0.75));
    colour = mix(colour, min(1.35 * tone.rgb + 0.06, 1.0), 0.6 * fine_);
    float rust = 0.85 * over(cloud((p + vec3(5.0, 2.0, 8.0)) * 2.2, 7, 0.72), 0.66 - 0.12 * wear, 0.74 - 0.10 * wear);
    colour = mix(colour, mix(vec3(0.10, 0.045, 0.02), vec3(0.24, 0.10, 0.04), cloud(p * 6.0, 4, 0.6)), rust);
    rough = mix(edge.w - 0.08 + 0.14 * lines + 0.22 * spots, 0.85, rust); metal = 1.0 - rust;
    height = lines * 0.02 * (wears.w > 0.5 ? 0.12 : 0.30); dirt = 0.6; dust = 0.05;
  } else if (kind == DARK) {
    float fine = cloud(p * 5.0, 7, 0.72), field = fine_ * 0.8 + fine + cloud(p * 0.9, 5, 0.6) * 0.8, bare = over(field - (1.62 - 0.30 * wear), 0.0, 0.08);
    colour = mix(mix(vec3(0.012, 0.012, 0.014), vec3(0.035, 0.034, 0.034), cloud(p * 1.5, 5, 0.6)), vec3(0.36, 0.35, 0.34), bare);
    rough = mix(0.30 + 0.26 * fine, 0.30, bare); metal = bare; height = cloud(p * 16.0, 4, 0.6) * 0.22 * 0.02; dirt = 0.4; dust = 0.08;
  } else if (kind == RUBBER) {
    colour = mix(colour, 2.2 * colour + 0.03, 0.4 * fine_);
    rough = 0.48 + 0.26 * cloud(p * 3.0, 6, 0.6); height = cloud(p * 10.0, 5, 0.7) * 0.30 * 0.025; dirt = 0.3; dust = 0.10;
  } else if (kind == PLASTIC) {                                                   // out of a mould that was made rough
    colour *= 0.80 + 0.40 * over(cloud(p * 11.0, 3, 0.62), 0.25, 0.75);
    const float E = 0.012; vec3 lean = vec3(grainAt(p + vec3(E, 0, 0)) - grainAt(p - vec3(E, 0, 0)), grainAt(p + vec3(0, E, 0)) - grainAt(p - vec3(0, E, 0)), grainAt(p + vec3(0, 0, E)) - grainAt(p - vec3(0, 0, E))) * 0.034 / (2.0 * E);
    lean *= smoothstep(0.07, 0.012, length(dFdx(own)) * 100.0);
    lean = turned * lean; n = normalize(n - (lean - dot(lean, n) * n)); rough = 0.66; dirt = 0.25;
  } else if (kind == SHINY) { coat = 1.0; coatRough = 0.03; rough = 0.2; }
  else if (kind == GLOW) { glow = colour * wears.z; colour *= 0.3; rough = 0.2; coat = 0.6; coatRough = 0.08; }
  else if (kind == GLASS) { colour = vec3(0.0); rough = 0.04; }
  else if (kind == SCREEN) {                                                      // round lights, looked at nine times for each dot so none flickers
    vec2 q = (own.xz - lit.xy) / lit.zw, dx = dFdx(q), dy = dFdy(q);
    for (int i = 0; i < 9; i++) {
      vec2 u = (q + (float(i % 3) - 1.0) / 3.0 * dx + (float(i / 3) - 1.0) / 3.0 * dy) * rows.xy; vec2 one = floor(u);
      if (any(lessThan(one, vec2(0.0))) || any(greaterThanEqual(one, rows.xy))) continue;
      vec3 c = texelFetch(dots, ivec2(one.x, rows.z * rows.y + rows.y - 1.0 - one.y), 0).rgb;
      glow += c * c * clamp((0.45 - length(u - one - 0.5)) * 10.0, 0.0, 1.0) / 9.0;
    }
    glow *= wears.z; colour = vec3(0.004); rough = 0.35; coat = 0.4; coatRough = 0.12;
  }

  if (height != 0.0) {                                                            // cm: how it rises and falls beside this dot leans the surface
    vec3 x = dFdx(at) * 100.0, y = dFdy(at) * 100.0, a = cross(y, n), b = cross(n, x); float area = dot(x, a);
    n = normalize(abs(area) * n - sign(area) * (dFdx(height) * a + dFdy(height) * b) * smoothstep(0.06, 0.01, length(x) + length(y)));
  }
  if (dirt > 0.0) {
    float spots = cloud(p * 1.6, 6, 0.65), deep = min(open, 1.0 - 0.30 * use.z * use.z);
    float grime = over(-(deep + (spots - 0.5) * 0.9), -0.82, -0.30) * dirt;
    float fall = over(up.z, 0.35, 0.95) * over(cloud(p * 2.3, 6, 0.7), 0.36, 0.66) * dust, off = max(grime, fall);
    colour = mix(mix(colour, vec3(0.018, 0.013, 0.009), grime), vec3(0.20, 0.165, 0.125), fall);
    rough = mix(rough, 0.78, off); metal *= 1.0 - off; coat *= 1.0 - off;
  }

  rough = clamp(rough, 0.04, 1.0);
  vec3 plain = colour * (1.0 - metal), shine = mix(vec3(0.04), colour, metal), light = vec3(0.0), top = vec3(0.0);
  float nv = max(dot(n, eyeWay), 1e-3), a2 = rough * rough, turn = 6.28318 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  vec3 bounce = reflect(-eyeWay, n);
  for (int k = 0; k < 4; k++) {
    vec3 to = lamps[k].at.xyz - at; float far = length(to); to /= far;
    float nl = dot(n, to), smooth_ = dot(up, to);
    if (nl <= 0.0 || smooth_ <= -0.05) continue;
    vec3 give = lamps[k].light.rgb * nl * seesLamp(k, up, turn) * smoothstep(-0.05, 0.12, smooth_);
    if (kind != GLASS) light += give * plain;
    vec3 h = normalize(to + eyeWay); float nh = max(dot(n, h), 0.0), vh = max(dot(eyeWay, h), 0.0), fresnel = pow(1.0 - vh, 5.0);
    float size = lamps[k].how.x * 1.6 / far;                                      // a lamp is not a point: its mirror image is as wide as it is
    float a = min(a2 + size * 0.5, 1.0), aa = a * a, d = nh * nh * (aa - 1.0) + 1.0, g = 0.25 / mix(nl * nv * 4.0 + 0.02, nl + nv, 0.5 + 0.5 * a);
    light += give * (shine + (1.0 - shine) * fresnel) * aa / (d * d) * 2.0 * g;
    if (coat > 0.0) { float c = min(coatRough * coatRough + size * 0.5, 1.0), cc = c * c, e = nh * nh * (cc - 1.0) + 1.0; top += give * (0.04 + 0.96 * fresnel) * cc / (e * e) * g * 2.0; }
  }
  float shut = open * (1.0 - 0.22 * use.z * use.z), rim = pow(1.0 - nv, 5.0), low = clamp(pow(nv + shut, exp2(-16.0 * a2 - 1.0)) - 1.0 + shut, 0.0, 1.0);
  light += plain * studio(n, 1.0) * 0.62 * shut;
  light += studio(bounce, rough) * (shine + (max(vec3(1.0 - rough), shine) - shine) * rim) * low;
  top += studio(bounce, coatRough) * (0.04 + 0.96 * rim) * low;
  light = light * (1.0 - coat * (0.04 + 0.96 * rim)) + top * coat + glow;
  light += vec3(0.10, 0.45, 1.0) * rows.w * (0.10 + 0.9 * pow(1.0 - nv, 2.0));    // a part that was just swapped in lights up for a moment
  float solid = 1.0;
  if (kind == GLASS) solid = 0.10 + 0.6 * rim;                                    // what is behind it stays as good as clear
  float most = max(light.r, max(light.g, light.b));
  result = vec4(light * squeeze / (1.0 + most * squeeze), solid);
}
