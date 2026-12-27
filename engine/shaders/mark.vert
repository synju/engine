#version 450
// Something flat that is not lit: a small thing that glows, the blur of something spinning, or a ball or a rod that points something out.
layout(set = 1, binding = 0) uniform Mark { mat4 view; vec4 middle, right, up; };
layout(location = 0) out vec2 at;                 // -1 to 1
void main() { at = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2.0 - 1.0; gl_Position = view * vec4(middle.xyz + right.xyz * at.x + up.xyz * at.y, 1.0); }
