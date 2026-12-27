#version 450
#extension GL_GOOGLE_include_directive : require
// The world outside: a whole round picture. Its ground lies flat on the real ground, so it
// moves the right way as you fly past the window.
#define NOISE set = 2, binding = 0
#include "common.glsl"
#include "lens.glsl"
layout(set = 2, binding = 1) uniform sampler2D around;
layout(set = 2, binding = 2) uniform sampler2D skyMask;
layout(std140, set = 3, binding = 0) uniform Here { Lens lens; vec3 tint; float cover; vec3 sunAt; float gloom; vec3 middle; float opened; float moment, heading, dome, ground; float squeeze; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
vec3 seen(vec3 c) { return squeeze > 0.0 ? c * squeeze / (1.0 + max(c.r, max(c.g, c.b)) * squeeze) : c; }      // as in surface.frag
void main() {
  vec3 d = normalize(wayOf(lens, at)), eye = lens.eye.xyz;
  vec3 o = eye - middle;
  float b = dot(o, d), t = -b + sqrt(max(b * b - dot(o, o) + dome * dome, 0.0));
  if (d.z < -0.001) t = min(t, (ground - eye.z) / d.z);
  vec3 way = normalize(o + d * t);
  vec2 uv = vec2(heading - atan(way.y, way.x) / 6.2831853, 0.5 + asin(clamp(way.z, -1.0, 1.0)) / 3.1415927);
  vec2 dx = dFdx(uv), dy = dFdy(uv); dx.x -= floor(dx.x + 0.5); dy.x -= floor(dy.x + 0.5);   // no seam behind you
  vec3 c = textureGrad(around, uv, dx, dy).rgb;
  float sky = textureGrad(skyMask, uv, dx, dy).r * step(0.0, way.z);
  if (opened < 0.5 && way.z > 0.01) sky = max(sky, smoothstep(1.05, 1.17, c.b / max(c.r, 0.02)) * smoothstep(0.2, 0.32, lum(c)));    // blue gaps between wires and roofs
  if (sky > 0.0 && (cover > 0.0 || opened > 0.0)) {                                        // another sky than in the photo
    float up = max(way.z, 0.0); vec2 p = way.xy / (up + 0.12) * 1.1 + moment * vec2(0.004, 0.0025);
    float thick = cloud(vec3(p, 4.0), 6, 0.55), fine = cloud(vec3(p * 2.7 + 9.0, 11.0 + moment * 0.004), 5, 0.6);
    vec3 sun = normalize(-sunAt), blue = mix(vec3(0.62, 0.74, 0.88), vec3(0.16, 0.33, 0.66), pow(up, 0.55));
    blue += vec3(1.0, 0.9, 0.7) * 0.5 * pow(max(dot(way, sun), 0.0), 24.0);
    blue = mix(blue, vec3(0.93, 0.94, 0.96), 0.75 * smoothstep(0.56, 0.75, thick) * smoothstep(0.0, 0.15, up));          // a few white ones
    vec3 grey = mix(vec3(0.44, 0.47, 0.52), vec3(0.9, 0.91, 0.93), smoothstep(0.28, 0.72, thick * 0.65 + fine * 0.35)) * (1.0 - gloom);
    grey = mix(grey, vec3(0.72, 0.74, 0.77) * (1.0 - 0.6 * gloom), smoothstep(0.22, 0.0, up) * 0.8);                       // far away they melt together
    float over = smoothstep(1.0 - cover * 1.05, 1.25 - cover * 1.05, thick * 0.6 + 0.2) * step(0.001, cover); over = max(over, smoothstep(0.85, 1.0, cover));
    c = mix(c, mix(mix(c, blue, opened), grey, over), sky);
  }
  if (cover > 0.0) c = mix(c, mix(c, vec3(lum(c)), 0.35) * (1.0 - 0.25 * gloom), cover * (1.0 - sky));
  result = vec4(seen(c * tint), 1.0);
}
