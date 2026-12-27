#version 450
#extension GL_GOOGLE_include_directive : require
// Blurs the picture of the room for surfaces of every roughness.
layout(set = 2, binding = 0) uniform samplerCubeArray from;
layout(set = 3, binding = 0) uniform Here { vec4 ahead, right, down; float rough, wide, most; };
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
void main() {
  vec2 p = at * 2.0 - 1.0; vec3 n = normalize(ahead.xyz + p.x * right.xyz + p.y * down.xyz);
  vec3 t = normalize(cross(abs(n.z) < 0.9 ? vec3(0,0,1) : vec3(1,0,0), n)), b = cross(n, t), sum = vec3(0.0); float all = 0.0;
  float a = rough * rough, a2 = a * a;
  for (int k = 0; k < 256; k++) {
    float u = (float(k) + 0.5) / 256.0, v = float(k) * 2.39996, c = sqrt((1.0 - u) / (1.0 + (a2 - 1.0) * u)), s = sqrt(max(1.0 - c * c, 0.0));
    vec3 h = t * s * cos(v) + b * s * sin(v) + n * c, l = 2.0 * c * h - n; float nl = dot(n, l);
    if (nl <= 0.0) continue;
    float d = max(c * c * (a2 - 1.0) + 1.0, a2), pdf = a2 / (3.14159 * d * d) * 0.25;
    float level = 0.5 * log2(1.0 / (256.0 * pdf) / (4.18879 / (wide * wide) / 2.0)) + 1.0;
    sum += min(textureLod(from, vec4(l, 0.0), max(level, 0.0)).rgb, most) * nl; all += nl;
  }
  result = vec4(sum / all, 1.0);
}
