#version 450
// All of the picture; at: 0 to 1 from its top left, as textures are read.
layout(location = 0) out vec2 at;
void main() { vec2 p = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1); at = p; gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0); }
