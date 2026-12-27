#version 450
// The parts of a panel: 0 a box with round corners, 1 a letter, 2 the arrow of a heading.
layout(set = 2, binding = 0) uniform sampler2D letters;           // how far from the edge of the letter, half is on it
layout(set = 3, binding = 0) uniform Here { vec4 colour, cell; vec2 size; float round_, kind; };        // round_: for a letter how many dots there are from none to all of it, for the arrow whether it is open
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
float line(vec2 p, vec2 a, vec2 b) { vec2 q = p - a, d = b - a; return length(q - d * clamp(dot(q, d) / dot(d, d), 0.0, 1.0)); }
void main() {
  vec2 p = (at - 0.5) * size;
  float d;
  if (kind < 0.5) { float r = min(round_, 0.5 * min(size.x, size.y)); vec2 q = abs(p) - size * 0.5 + r; d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }
  else if (kind < 1.5) d = (0.5 - textureLod(letters, mix(cell.xy, cell.zw, at), 0.0).r) * round_;
  else {
    if (round_ < 0.5) p = vec2(p.y, p.x);          // folded: it points to the right
    float s = size.x;
    d = min(line(p, vec2(-0.34, -0.17) * s, vec2(0.0, 0.17) * s), line(p, vec2(0.34, -0.17) * s, vec2(0.0, 0.17) * s)) - 0.07 * s;
  }
  float much = colour.a * clamp(0.5 - d, 0.0, 1.0);
  result = vec4(colour.rgb * much, much);
}
