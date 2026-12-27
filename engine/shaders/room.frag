#version 450
// Plain colours: no light yet, only as much shade as it takes to see shapes.
layout(set = 2, binding = 0) uniform sampler2D drawn;
layout(set = 3, binding = 0) uniform Look { vec4 colour; vec4 change; };   // w: has a picture; saturation, value, glow, how solid
layout(location = 0) in vec3 way;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec3 toEye;
layout(location = 0) out vec4 result;
vec3 hueSat(vec3 c) {                             // as in kit.py
  float high = max(c.r, max(c.g, c.b)), low = min(c.r, min(c.g, c.b));
  float s = high > 0.0 ? (high - low) / high : 0.0, t = min(s * change.x, 1.0);
  vec3 pure = high > low ? (high - c) / (high - low) : vec3(0.0);
  return high * change.y * (1.0 - t * pure);
}
void main() {
  vec3 picked = texture(drawn, uv).rgb;           // always looked up: how sharp comes from its neighbours
  vec3 base = colour.rgb * (colour.w > 0.5 ? hueSat(picked) : vec3(1.0));
  vec3 n = normalize(way);
  float shade = 0.4 + 0.35 * abs(dot(n, normalize(toEye))) + 0.25 * (0.5 + 0.5 * n.z);
  vec3 light = clamp(base * mix(shade, 1.0, change.z), 0.0, 1.0);
  result = vec4(mix(light * 12.92, 1.055 * pow(light, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, light)), change.w);
}
