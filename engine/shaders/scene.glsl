// What every part of the picture is told: the same as struct Scene in look.cpp. LINE: which block it is.
#define ZONES 9
#define VOIDS 4
layout(std140, SCENE) uniform Scene {
  mat4 view;                                      // from the world to the picture
  vec3 eye; float upward;                         // upward: -1, or 1 in the sides of a cube, which are drawn mirrored
  vec3 skyOut; float lampOut;                     // how much more light there is outside than in light.bin: from the sky, of lamps
  vec2 screen; float squeeze, aoOn;
  float usualLight, usualOut, outPart, glowPart;  // what most of the rooms gets, and what most of the yard gets
  float wet, rainNow, moment, roomReady;
  int roomMany, roomAreas, roomOnly, lightRows;
  vec3 sunWay; float sunSoft;
  vec3 sunColour; float sunOn;
  float sunDeep, sunWide, sunFine, roomLevels;
  mat4 sunView;
  vec4 groundBox;
  vec4 roomLow[ZONES], roomHigh[ZONES], roomEye[ZONES];       // roomEye.w: what most of it got when what it reflects was drawn
  vec4 roomVoid[VOIDS];                           // see StoredRoom::voids
  vec4 rained;                                    // x: how long it has rained, faster in heavier rain
  vec4 shining[8];                                // each kind of lamp as it is now
  vec4 sunNear;                                   // the sun's finer picture of what is close by: its middle in the other one, how many times finer, dots; 0 for none
};
// How far into a notch of the building a place is, m; less than nothing: in none.
float inVoid(vec2 p) {
  float most = -1000.0;
  for (int k = 0; k < VOIDS; k++) { vec2 a = p - roomVoid[k].xy, b = roomVoid[k].zw - p; most = max(most, min(min(a.x, a.y), min(b.x, b.y))); }
  return most;
}
// A shed or garage is lit as the yard is, and eyes see into its corners all the same: the darker beside the yard, the more
// is made of the light there. Of the light itself, not of the place, so no line shows at the door. x: light, 1 for what most of the yard gets.
float lifted(float x) { return x * clamp(pow(max(x, 1e-5), -0.68), 1.0, 25.0); }
float unlifted(float y) { return y >= 1.0 ? y : y > 0.22 ? pow(y, 3.125) : y * 0.04; }
bool inShed(vec3 p) {
  for (int k = roomAreas; k < roomMany - 1; k++) if (all(greaterThan(p, roomLow[k].xyz)) && all(lessThan(p, roomHigh[k].xyz))) return true;
  return false;
}
