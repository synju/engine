// What hangs and was bumped leans over around where it is fixed: the same as struct Sways in look.cpp. swayAt: that place and
// how wide it is; swayBy: how far over, and its lowest point.
layout(std140, set = 1, binding = 1) uniform Sways { vec4 swayAt[4], swayBy[4]; int swayMany; };
vec3 swayed(vec3 at, inout vec3 way) {
  for (int k = 0; k < swayMany; k++) {
    vec3 off = at - swayAt[k].xyz;
    if (off.z > 0.0 || at.z < swayBy[k].z || max(abs(off.x), abs(off.y)) > swayAt[k].w) continue;
    vec2 lean = swayBy[k].xy * smoothstep(0.0, 0.08, -off.z); float a = length(lean);
    if (a < 1e-5) break;
    vec3 axis = vec3(lean.y, -lean.x, 0.0) / a; float s = sin(a), c = cos(a);
    way = way * c + cross(axis, way) * s + axis * dot(axis, way) * (1.0 - c);
    return swayAt[k].xyz + off * c + cross(axis, off) * s + axis * dot(axis, off) * (1.0 - c);
  }
  return at;
}
