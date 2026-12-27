#version 450
layout(set = 3, binding = 0) uniform Look { vec4 back; };
layout(location = 0) in vec2 spot;
layout(location = 1) in vec2 away;
layout(location = 0) out vec4 colour;
/** How much of this pixel a line covers; far away, where many lines share a pixel, their average. */
float lines(vec2 at, float wide) {
  vec2 pixel = max(fwidth(at), 1e-6), thick = max(vec2(wide), pixel), far = abs(fract(at - 0.5) - 0.5);
  vec2 there = clamp((thick - far) / pixel, 0.0, 1.0) * wide / thick;
  there = mix(there, vec2(2.0 * wide), clamp(pixel * 2.0 - 0.5, 0.0, 1.0));
  return max(there.x, there.y);
}
void main() {
  float fine = lines(spot, 0.006) * 0.35, coarse = lines(spot / 10.0, 0.0012) * 0.8;
  float fade = 1.0 - smoothstep(30.0, 140.0, length(away));
  colour = vec4(mix(back.rgb, vec3(0.62, 0.70, 0.78), max(fine, coarse) * fade), 1.0);
}
