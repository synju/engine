#version 450
// One big square on the floor that moves along with the eye.
layout(set = 1, binding = 0) uniform Place { mat4 view; vec4 eye; };
layout(location = 0) out vec2 spot;
layout(location = 1) out vec2 away;
void main() {
  away = (vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2.0 - 1.0) * 150.0;
  spot = eye.xy + away;
  gl_Position = view * vec4(spot, 0.0, 1.0);
}
