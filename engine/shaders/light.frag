#version 450
// The soft light of this moment: a sum of what each place gets from the sky, from each way the sun shines and from each
// kind of lamp. First third: from outside; then of lamps; then what windows give straight, see panes.py.
layout(set = 2, binding = 0) uniform sampler2DArray layers;
layout(set = 2, binding = 1) uniform sampler2D before;         // the light that was there, while this one fades in
layout(set = 3, binding = 0) uniform Now { ivec4 size; vec4 day[16], bulbs[16], panes[16], share; };       // rows, how many layers, and how many of the windows after those
layout(location = 0) out vec4 result;
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy); int part = p.y / size.x; bool lamps = part == 1; p.y -= part * size.x;
  vec3 sum = vec3(0.0);
  for (int m = 0; m < (part == 2 ? size.z : size.y); m++) {
    vec3 now = part == 2 ? panes[m].rgb : lamps ? bulbs[m].rgb : day[m].rgb;
    if (now.r + now.g + now.b <= 0.0) continue;
    vec4 v = texelFetch(layers, ivec3(p, part == 2 ? size.y + m : m), 0);
    sum += floor(v.rgb * 255.0 + 0.5) * exp2(floor(v.a * 255.0 + 0.5) - 136.0) * now;
  }
  sum = min(sum, 6e4);
  if (share.x < 1.0) sum = mix(texelFetch(before, ivec2(gl_FragCoord.xy), 0).rgb, sum, share.x);
  result = vec4(sum, 1.0);
}
