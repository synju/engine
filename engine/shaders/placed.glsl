// Where a shape stands that is in the room more than once, the same as StoredRoom::Placed: from its first place to this one, and how much
// further its light is in the stored light.
layout(std140, set = 1, binding = 2) uniform Placed { vec4 stands[3]; int lightsOn; };
vec3 placed(vec3 at) { vec4 p = vec4(at, 1.0); return vec3(dot(stands[0], p), dot(stands[1], p), dot(stands[2], p)); }
// Things are stretched a little, each way by its own: what faces a way is then not turned as the thing is.
vec3 turned(vec3 way) { return vec3(dot(cross(stands[1].xyz, stands[2].xyz), way), dot(cross(stands[2].xyz, stands[0].xyz), way), dot(cross(stands[0].xyz, stands[1].xyz), way)); }
