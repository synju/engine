#version 450
// One sort of thing in an effect. The sums are Effekseer's own, in the colours of a screen; at the end they become light.
layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D bumps;
layout(set = 2, binding = 2) uniform sampler2D solid;
layout(set = 2, binding = 3) uniform sampler2D moves;
layout(set = 2, binding = 4) uniform sampler2D other;
layout(set = 2, binding = 5) uniform sampler2D otherSolid;
layout(set = 2, binding = 6) uniform sampler2D otherMoves;
layout(set = 2, binding = 7) uniform sampler2D depth;             // of the room
layout(set = 2, binding = 8) uniform sampler2D behind;            // the picture without it
layout(set = 3, binding = 0) uniform How {
  vec4 light;                                     // what its white gives, or what falls on it
  vec4 soft;                                      // over how many metres it fades where it meets something, and right before the eye, from where; w: the depth of one metre
  vec4 edge; float edgeFrom, edgeMuch, movesMuch, otherMuch;
  vec4 rim, rimFrom, rimTo;                       // x: whether its rim has another colour, y: how that is mixed, z: how narrow
  vec4 ahead;                                     // which way one looks
  vec2 screen; float bends, more; int mix_, blends, lit, slides;
};
layout(location = 0) in vec4 colour;
layout(location = 1) in vec4 uvs;
layout(location = 2) in vec4 bent;
layout(location = 3) in vec4 second;
layout(location = 4) in vec4 facing;
layout(location = 5) in vec4 next;
layout(location = 6) in vec4 right;
layout(location = 7) in vec4 across;
layout(location = 8) in vec4 here;
layout(location = 9) in vec3 fire;
layout(location = 0) out vec4 result;
vec3 lightOf(vec3 c) { c = max(c, 0.0); return mix(pow((c + 0.055) / 1.055, vec3(2.4)), c / 12.92, lessThan(c, vec3(0.04045))); }
vec2 moved(sampler2D by, vec2 at, float much) { vec2 to = texture(by, at).xy * 2.0 - 1.0; return vec2(to.x, -to.y) * much; }
void main() {
  bool bend = bends != 0.0;
  // How far the room is behind it. It is drawn without a depth picture of its own, so what is hidden goes here.
  float away = soft.w / gl_FragCoord.z, z = textureLod(depth, gl_FragCoord.xy / screen, 0.0).r, room = z < 1e-6 ? 1e6 : soft.w / z;
  if (away > room) discard;
  vec2 off = moved(moves, bent.xy, movesMuch);
  vec4 tint = bend ? vec4(1.0, 1.0, 1.0, colour.a) : colour, c = texture(picture, uvs.xy + off) * tint;
  if (slides == 1) c = mix(c, texture(picture, next.xy + off) * tint, next.z);
  vec4 s = texture(solid, uvs.zw + off); c.a *= s.r * s.a;
  if (blends >= 0) {
    vec2 to = moved(otherMoves, second.zw, otherMuch);
    vec4 o = texture(other, bent.zw + to), os = texture(otherSolid, second.xy + to); o.a *= os.r * os.a;
    vec3 much = o.rgb * o.a;
    c.rgb = blends == 0 ? much + c.rgb * (1.0 - o.a) : blends == 1 ? c.rgb + much : blends == 2 ? c.rgb - much : c.rgb * much;
  }
  if (rim.x > 0.5) {
    vec4 r = mix(rimTo, rimFrom, pow(clamp(dot(-ahead.xyz, normalize(facing.xyz)), 0.0, 1.0), rim.z));
    c.rgb = rim.y < 0.5 ? c.rgb + r.rgb : rim.y < 1.5 ? c.rgb - r.rgb : c.rgb * r.rgb;
    c.a *= r.a;
  }
  float fade = min(soft.x > 0.0 ? (room - away) / soft.x : 1.0, soft.y > 0.0 ? (away - soft.z) / soft.y : 1.0);
  c.a = min(c.a, 1.0) * clamp(fade, 0.0, 1.0);
  if (c.a <= max(facing.w, 0.0)) discard;
  if (bend) {                                     // the colours of its picture say how far what is behind it is moved
    vec2 p = here.xy / here.w, to = (c.xy * 2.0 - 1.0) * colour.xy * bends, at = p + (right.xy / right.w - p) * to.x + (across.xy / across.w - p) * to.y;
    result = vec4(textureLod(behind, vec2(at.x * 0.5 + 0.5, 0.5 - at.y * 0.5), 0.0).rgb * c.a, c.a);
    return;
  }
  vec3 shows = lightOf(c.a - facing.w > edgeFrom ? c.rgb : edge.rgb * edgeMuch) * more;
  // mix_: 0 all of it, 1 over what is there, 2 added to it; 3 and 4 take away and multiply, and give by how much there is less.
  if (mix_ == 3) { result = vec4(1.0 - min(shows * c.a, 1.0), 1.0); return; }
  if (mix_ == 4) { result = vec4(min(shows, 1.0), 1.0); return; }
  if (lit == 1 && textureSize(bumps, 0).x > 1) {  // uneven: some of it gets less of the light, which comes from above
    shows *= 0.7 + 0.3 * (texture(bumps, uvs.xy).y * 2.0 - 1.0);
  }
  shows *= light.rgb + (lit == 1 ? fire : vec3(0.0));
  result = mix_ == 0 ? vec4(shows, 1.0) : vec4(shows * c.a, mix_ == 2 ? 0.0 : c.a);
}
