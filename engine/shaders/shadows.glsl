// How much of the sun and of each lamp gets to a place. For shadows.frag, which works it out for all that is seen, once for each
// dot; and for surface.frag, for what that leaves out. Needs scene.glsl, sunMap, sunNearMap and bulbMap.
// SPARING: fewer looks, for where dots are evened out with those next to them afterwards.
#ifdef SPARING
#define FEWER(much, few) (few)
#else
#define FEWER(much, few) (much)
#endif
bool tiny = false;                                       // on something so small, or seen so small, that nobody can tell how soft a shadow is
float evenly() { return fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2832; }     // a turn that differs from dot to dot, but spread evenly: no grain
// How far the sun sees there: in the picture of the whole plot, or the finer one of what is close by.
bool closeBy = false; float sunAcross, sunDots;
float sunSees(vec2 spot) { return 1.0 - (closeBy ? textureLod(sunNearMap, spot, 0.0).r : textureLod(sunMap, spot, 0.0).r); }
// How much of the sun reaches this place. The picture of depths the sun sees is compared with
// the plane this triangle lies in, exactly where each point of it was taken: so a slanted wall
// does not shade itself, and yet a thing that touches it does.
bool scattered = false;                                  // whether that looked around in a way of its own
// plane: which way the flat piece faces that this place is on; n: the shape it stands for; hollow: 1 inside something hollow, else 0.05.
float sunlightAt(vec3 place, vec3 plane, vec3 n, float hollow) {
  scattered = false;
  if (sunOn < 0.5) return 0.0;
  // Where something round turns away from the sun, its flat faces are already turned: go by the round shape.
  float round_ = dot(plane, -sunWay) < 0.05 ? 0.004 : 0.0;
  if (round_ > 0.0) plane = n;
  vec4 p = sunView * vec4(place + n * round_, 1.0);
  vec3 q = vec3(p.xy * 0.5 + 0.5, p.z);
  if (q.x < 0.0 || q.y < 0.0 || q.x > 1.0 || q.y > 1.0) return 1.0;
  vec2 close = (q.xy - sunNear.xy) * sunNear.z + 0.5; closeBy = sunNear.z > 0.0 && all(lessThan(abs(close - 0.5), vec2(0.45)));
  sunAcross = sunWide; sunDots = sunFine;
  if (closeBy) { q.xy = close; sunAcross /= sunNear.z; sunDots = sunNear.w; }
  vec3 right = normalize(vec3(sunView[0].x, sunView[1].x, sunView[2].x)), up = normalize(vec3(sunView[0].y, sunView[1].y, sunView[2].y));
  float away = dot(plane, sunWay); away = (away < 0.0 ? -1.0 : 1.0) * max(abs(away), 0.02);
  vec2 slope = -vec2(dot(plane, right), dot(plane, up)) / away * sunAcross / sunDeep;
  float lean = length(slope) * sunDeep / sunAcross, slack = (0.0002 + lean * 0.00005 + round_) / sunDeep;
  float loose = 0.2 * (1.0 + lean) * sunAcross / sunDeep;   // round things are made of flat faces: the next one leans in a little
  float turn = evenly(), wide = max(0.06, sunSoft * 2.5) / sunAcross, near = 0.0, found = 0.0;
  if (tiny) {
    for (int k = 0; k < 4; k++) {
      float r = 0.012 / sunAcross * sqrt((float(k) + 0.5) / 4.0), a = float(k) * 2.4 + turn;
      vec2 spot = (floor((q.xy + r * vec2(cos(a), sin(a))) * sunDots) + 0.5) / sunDots, off = spot - q.xy;
      found += step(q.z + dot(slope, off) - slack - loose * length(off), sunSees(spot));
    }
    return found / 4.0;
  }
  for (int k = 0; k < 8; k++) {
    float r = sqrt((float(k) + 0.5) / 8.0), a = float(k) * 2.4 + turn;
    vec2 spot = (floor((q.xy + r * wide * vec2(cos(a), sin(a))) * sunDots) + 0.5) / sunDots, off = spot - q.xy;
    float d = sunSees(spot);
    if (d < q.z + dot(slope, off) - slack - loose * length(off)) { near += d; found += 1.0; }
  }
  vec2 part = fract(q.xy * sunDots - 0.5); float shut = 0.0;
  for (int k = 0; k < 4; k++) {                           // and right here, where something thin is easily missed
    vec2 one = vec2(k / 2, k - k / 2 * 2), spot = (floor(q.xy * sunDots - 0.5) + one + 0.5) / sunDots, off = spot - q.xy;
    float d = sunSees(spot);
    if (d < q.z + dot(slope, off) - slack - loose * hollow * length(off)) {
      near += d; found += 1.0;
      vec2 share = mix(1.0 - part, part, one);
      shut += share.x * share.y * (1.0 - clamp((q.z - d) * sunDeep * sunSoft / 0.0015, 0.0, 1.0));   // a shadow starts sharp where things touch
    }
  }
  float sharp = 1.0 - min(shut, 1.0);
  if (found < 0.5) return 1.0;
  float soft = clamp((q.z - near / found) * sunDeep * sunSoft, 0.0015, 0.08) / sunAcross, lit = 0.0;
  if (soft * sunDots < 2.5) {                             // an edge finer than the dots of that picture: evened out between them, or it goes in steps
    vec2 from_ = floor(q.xy * sunDots - 0.5), in_ = q.xy * sunDots - 0.5 - from_; float all_ = 0.0;
    for (int k = 0; k < 16; k++) {
      vec2 one = vec2(k / 4, k - k / 4 * 4) - 1.0, spot = (from_ + one + 0.5) / sunDots, off = spot - q.xy, share = max(1.0 - abs(one - in_) * 0.5, 0.0);
      lit += share.x * share.y * step(q.z + dot(slope, off) - slack - loose * length(off), sunSees(spot)); all_ += share.x * share.y;
    }
    return lit / all_ * sharp;
  }
  scattered = true;
  int many = soft * sunAcross > 0.012 ? FEWER(36, 16) : FEWER(14, 12);            // a wide soft edge needs more looks
  for (int k = 0; k < many; k++) {
    int m = k * 5 - k * 5 / many * many;                  // all over it from the start: where the first few agree it is no edge
    float r = sqrt((float(m) + 0.5) / float(many)), a = float(m) * 2.4 + turn;
    vec2 spot = (floor((q.xy + r * soft * vec2(cos(a), sin(a))) * sunDots) + 0.5) / sunDots, off = spot - q.xy;
    lit += step(q.z + dot(slope, off) - slack - loose * length(off), sunSees(spot));
    if (k == 8 && (lit < 0.5 || lit > 8.5)) return lit / 9.0 * sharp;
  }
  return lit / float(many) * sharp;
}
// Which way is where in a lamp's picture: a sphere unfolded to a square.
float bulbSees(int k, vec3 d) {
  d /= abs(d.x) + abs(d.y) + abs(d.z);
  vec2 p = d.z >= 0.0 ? d.xy : (1.0 - abs(d.yx)) * vec2(d.x >= 0.0 ? 1.0 : -1.0, d.y >= 0.0 ? 1.0 : -1.0);
  return texelFetch(bulbMap, ivec2(clamp((p * 0.5 + 0.5) * 1536.0, 0.5, 1536.0 - 0.5)) + ivec2(k % 5, k / 5) * 1536, 0).r;
}
// How much of the lamp is seen from here. The place is on a flat piece: what the lamp should see that way is where that piece is.
float bulbShade(int k, vec3 plane, vec3 way, float far, float wide, float turn, bool faint) {
  vec3 a = normalize(cross(abs(way.z) < 0.9 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0), way)), b = cross(way, a);
  float up = dot(plane, way), slack = 0.004 + far * 0.004, near = 0.0, found = 0.0, look_ = clamp(wide * 2.0 / far, 0.007, 0.14);
  if (faint) {                                    // it gives only a little of the light here: nobody sees how soft its shadow is
    for (int t = 0; t < 5; t++) {
      float r = 0.012 * sqrt((float(t) + 0.3) / 5.0), g = float(t) * 2.4 + turn; vec3 d = normalize(way + r * (cos(g) * a + sin(g) * b));
      found += step(far * up / min(dot(plane, d), -0.02) - slack - r * far * 0.05, bulbSees(k, d));
    }
    return found / 5.0;
  }
  for (int t = 0; t < FEWER(12, 8); t++) {                  // closest together in the middle: what is near this place only counts there
    float r = look_ * (float(t) + 0.5) / FEWER(12.0, 8.0), g = float(t) * 2.4 + turn; vec3 d = normalize(way + r * (cos(g) * a + sin(g) * b));
    float here = far * up / min(dot(plane, d), -0.02), z = bulbSees(k, d), much = 1.0 - smoothstep(1.0, 1.6, r / max(wide * (far - z) / (max(z, 0.02) * far), 0.005));     // from so far aside it hides nothing of the lamp
    if (z < here - slack - r * far * 0.05) { near += z * much; found += much; }
  }
  if (found < 0.01) return 1.0;
  near /= found;
  // Never sharper than two dots of the lamp's picture (each 0.0024 across), or those would show as teeth.
  float soft = clamp(wide * (far - near) / (max(near, 0.02) * far), 0.005, 0.14), lit = 0.0;
  for (int t = 0; t < FEWER(24, 14); t++) {                  // eight looks do, but where it is neither light nor dark
    if (t == 8 && (lit < 0.5 || lit > 7.5)) return lit / 8.0;
    float r = soft * sqrt((float(t < 8 ? t * 3 + 1 : FEWER((t - 8) / 2 * 3 + (t - 8) % 2 * 2, (t - 8) * 4 + 2)) + 0.5) / 24.0), g = float(t) * 2.4 + turn; vec3 d = normalize(way + r * (cos(g) * a + sin(g) * b));
    lit += step(far * up / min(dot(plane, d), -0.02) - slack - r * far * 0.05, bulbSees(k, d));
  }
  return lit / FEWER(24.0, 14.0);
}
