#version 450
// A part of a panel. place: left, top, width, height, all 0 to 1 of the panel; at: 0 to 1 in the part.
layout(set = 1, binding = 0) uniform Place { vec4 place; };
layout(location = 0) out vec2 at;
void main() { at = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1); vec2 p = place.xy + at * place.zw; gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0); }
