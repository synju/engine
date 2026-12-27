float hash(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float lum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
#ifdef NOISE
layout(NOISE) uniform sampler3D noiseMap;         // Blender-like noise worked out once, repeating every 32
#ifdef FLAT_NOISE
float noise(vec3 p) { return textureLod(noiseMap, p / 32.0, 0.0).r * 2.0 - 1.0; }
#else
float noise(vec3 p) { return texture(noiseMap, p / 32.0).r * 2.0 - 1.0; }
#endif
float cloud(vec3 p, int octaves, float rough) {
  float sum = 0.0, high = 1.0, all = 0.0;
  for (int n = 0; n < octaves; n++) { sum += high * noise(p); all += high; high *= rough; p = p * 2.0 + 11.7; }
  return clamp(0.5 + 0.5 * sum / all, 0.0, 1.0);
}
// A lawn is never one green: lush and pale parts, dry ones, thin ones. w: how well it grows there, 0 to 1.
vec4 lawnTone(vec2 p) {
  float a = smoothstep(0.32, 0.68, cloud(vec3(p * 0.42, 3.0), 3, 0.55)), b = smoothstep(0.55, 0.74, cloud(vec3(p * 0.95, 9.0), 4, 0.6)), c = smoothstep(0.3, 0.7, cloud(vec3(p * 4.3, 15.0), 3, 0.6));
  vec3 tone = mix(vec3(0.68, 0.84, 0.72), vec3(1.2, 1.1, 0.95), a) * (0.8 + 0.4 * c);
  return vec4(mix(tone, tone * vec3(1.75, 1.22, 1.15), 0.65 * b), (0.35 + 0.65 * c) * (1.0 - 0.45 * b));
}
#endif
