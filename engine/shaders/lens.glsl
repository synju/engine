// From a dot of the picture back to the world. ahead: one metre; right, up: half the picture at one metre.
struct Lens { vec4 eye, ahead, right, up; };      // eye.w: the depth of what is one metre away
vec3 wayOf(Lens l, vec2 at) { return l.ahead.xyz + (at.x * 2.0 - 1.0) * l.right.xyz + (1.0 - at.y * 2.0) * l.up.xyz; }
