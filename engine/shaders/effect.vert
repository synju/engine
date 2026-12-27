#version 450
// The corners of effects, worked out by effects.cpp anew for each picture: four for each square, nine numbers of four for each corner.
layout(set = 0, binding = 0) uniform sampler2D corners;
layout(set = 1, binding = 0) uniform Where { mat4 view; int first; };
layout(location = 0) out vec4 colour;
layout(location = 1) out vec4 uvs;                // its picture, and how solid it is
layout(location = 2) out vec4 bent;               // what moves those, and a second picture
layout(location = 3) out vec4 second;             // how solid that one is, and what moves it
layout(location = 4) out vec4 facing;             // w: less solid than this is nothing
layout(location = 5) out vec4 next;               // the picture after this one, and how far it is towards that
layout(location = 6) out vec4 right;              // in the picture: a metre along it, and across; and it itself
layout(location = 7) out vec4 across;
layout(location = 8) out vec4 here;
layout(location = 9) out vec3 fire;               // the light of what burns, on what does not shine itself
void main() {
  const int ORDER[6] = int[](3, 1, 0, 3, 0, 2);
  int one = first + gl_VertexIndex / 6 * 4 + ORDER[gl_VertexIndex % 6];
  ivec2 at = ivec2(one % 256 * 9, one / 256);
  vec4 all[9];
  for (int k = 0; k < 9; k++) all[k] = texelFetch(corners, at + ivec2(k, 0), 0);
  colour = all[1]; uvs = all[2]; bent = all[3]; second = all[4]; facing = all[5]; next = all[7]; fire = all[8].xyz;
  vec3 along = all[6].xyz;
  here = gl_Position = view * vec4(all[0].xyz, 1.0);
  right = view * vec4(all[0].xyz + along, 1.0);
  across = view * vec4(all[0].xyz + cross(facing.xyz, along) * all[6].w, 1.0);
}
