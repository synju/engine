#version 450
layout(set = 3, binding = 0) uniform Mark { vec4 colour; float size, kind, turned, seen; };           // size: half as wide, m; kind: as in movers.h
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
void main() {
  float r = length(at);
  if (kind > 1.5) {
    float away = kind > 2.5 ? abs(at.x) : r, in_ = 1.0 - smoothstep(1.0 - fwidth(away), 1.0, away);
    result = vec4(colour.rgb * (0.55 + 0.45 * sqrt(max(1.0 - away * away, 0.0))), 1.0) * in_ * seen;
    return;
  }
  if (kind < 0.5) { vec2 edge = 1.0 - smoothstep(1.0 - fwidth(at), vec2(1.0), abs(at)); float in_ = edge.x * edge.y; result = vec4(colour.rgb * in_, in_); return; }
  // Two blades, too fast to be seen: how much of a turn they cover at each distance from the middle, and their tips.
  float wide = size * 0.332 * smoothstep(0.08, 0.35, r) * (1.0 - 0.45 * smoothstep(0.47, 1.0, r)), a = atan(at.y, at.x);
  float cover = 2.0 * wide / (6.2832 * max(r * size, 0.002)) * smoothstep(1.0, 0.97, r) * (1.0 + 0.3 * cos(2.0 * (a - turned)));
  float rim = smoothstep(0.86, 0.957, r) * smoothstep(1.0, 0.97, r) * min(1.0, 0.0234 / max(fwidth(r), 1e-6));   // faint when thinner than a pixel
  result = vec4(colour.rgb * (0.3 * cover + 0.05 * rim), 0.95 * cover + 0.12 * rim) * seen;
}
