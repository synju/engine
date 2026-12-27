#version 450
layout(set = 1, binding = 0) uniform Place { mat4 view; vec4 eye; };
layout(location = 0) in vec3 at;
layout(location = 1) in vec2 folded;
layout(location = 2) in vec2 spot;
layout(location = 0) out vec3 way;
layout(location = 1) out vec2 uv;
layout(location = 2) out vec3 toEye;
void main() {
  way = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));                 // see packedWay in stored_room.cpp
  if (way.z < 0.0) way.xy = (1.0 - abs(way.yx)) * vec2(way.x < 0.0 ? -1.0 : 1.0, way.y < 0.0 ? -1.0 : 1.0);
  uv = spot; toEye = eye.xyz - at;
  gl_Position = view * vec4(at, 1.0);
}
