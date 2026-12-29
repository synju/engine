#version 450
layout(set = 3, binding = 0) uniform Cloud { float bright; };
layout(location = 0) in vec2 at;
layout(location = 1) in vec3 colour;
layout(location = 0) out vec4 result;
void main() {
  float away = length(at), in_ = 1.0 - smoothstep(max(1.0 - 1.5 * fwidth(away), 0.0), 1.0, away);
  result = vec4(colour * bright, 1.0) * in_;
}
