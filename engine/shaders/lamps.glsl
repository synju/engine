// The lamps that are on: the same as struct Bulbs in look.cpp. bulbLow.w: which picture is its own, and 64 times one more than its slot, see shadows.frag.
#define BULBS 24
layout(std140, LAMPS) uniform Bulbs { vec4 bulbAt[BULBS], bulbLight[BULBS], bulbLow[BULBS], bulbHigh[BULBS], bulbFrom[BULBS], bulbTo[BULBS], bulbAxis[BULBS]; float bulbLeast; int bulbMany; float paneShare, beamOut;     // beamOut: how much of a beam counts outside
  mat4 beamSees[2]; vec4 bulbWay[BULBS], bulbEdge[BULBS];     // of beams and spots: way, how focused; from which cosine to which, how near it starts, how far it gets
  vec4 pane, paneLow, paneHigh; mat4 paneSees; vec4 paneCurve[3];  // the glass that mirrors what is in mirrorMap: its plane, where it is (w: how far it may be turned from that plane, and lie from it), the eye behind it, and which way it faces at each place
  vec4 backLow[2], backHigh[2], back[2]; };  // of fires in a room: that room, and what light its walls throw back
