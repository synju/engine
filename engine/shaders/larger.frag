#version 450
// The finished picture made larger, for a screen of more dots than are drawn. Catmull-Rom in nine looks: sharper than simply blending.
layout(set = 2, binding = 0) uniform sampler2D from;
layout(set = 3, binding = 0) uniform Here { vec2 screen; };   // how many dots it was drawn with
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
void main() {
  vec2 p = at * screen, middle = floor(p - 0.5) + 0.5, f = p - middle;
  vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), both = w1 + w2;
  vec2 x[3] = vec2[](( middle - 1.0) / screen, (middle + w2 / both) / screen, (middle + 2.0) / screen), w[3] = vec2[](w0, both, w3);
  vec3 all = vec3(0.0), low = vec3(1.0), high = vec3(0.0);
  for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) all += textureLod(from, vec2(x[i].x, x[j].y), 0.0).rgb * w[i].x * w[j].y;
  for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { vec3 one = textureLod(from, (middle + vec2(i, j)) / screen, 0.0).rgb; low = min(low, one); high = max(high, one); }
  result = vec4(clamp(all, low, high), 1.0);                  // no bright or dark rims around edges
}
