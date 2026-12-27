#version 450
// The same as solid.vert for things that move: where they are and how they are turned is told apart.
layout(set = 1, binding = 0) uniform Place { mat4 view; };
layout(set = 1, binding = 1) uniform Body { mat4 body; };
layout(location = 0) in vec3 position;
layout(location = 0) out vec3 at;
invariant gl_Position;
void main() { vec4 here = body * vec4(position, 1.0); at = here.xyz; gl_Position = view * here; }
