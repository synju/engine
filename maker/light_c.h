// What we use of the asset library's glow.c, coarse.c and light.c. What each does is written there.
#pragma once

extern "C" {
struct GlowRoom {                                 // "Room" in glow.c: the same fields in the same order
  const float* point; const int *tri, *tri_kind, *site_of;
  const float *clear, *probe, *back;
  const unsigned char* out;
  const float *gate, *sun, *spot;
  const int* lamp;
  const unsigned char* flat;
  const float *shed, *door;
  int tris, kinds, sites, gates, suns, lamps, groups, drone_tri, drone_site, drone_end, bounces, sheds, doors, rough;
  int* cell;
};
struct Glow;                                      // the light in steps
enum GlowHow : unsigned char { GLOW_FEW_ROUGH, GLOW_ROUGH, GLOW_WELL };
Glow* glow_new(const GlowRoom* room, float* direct, float* shines);
void glow_free(Glow* g);
void glow_ground(Glow* g, int hurry, const float* field, int across, int along, unsigned char* open_);
void glow_looks(Glow* g, const unsigned char* how, int again);
void glow_light(Glow* g, int hurry, float* soft, float* pane, float* reach);
void glow_shade(const Glow* g, int hurry, const float* box, int many, int wide, unsigned char* out);
void glow_meets(const Glow* g, const float* from, const float* way, int many, int* site);
void pack(const GlowRoom* r, const float* direct, const float* soft, const float* pane, unsigned char* out, long layer);

struct SimpleCopy;                                // "Copy" in coarse.c
SimpleCopy* coarse(const float* point, const int* tri, const int* kind, const int* first, int things, const float* sizes, int copies, int* tris, int* news);
void coarse_take(SimpleCopy* all, int count, int points, int* tri, int* kind, int* from, float* at);
void cover(const float* point, int stride, const int* tri, long count, const float* box, int wide, int high, float* out);

void nudge(int items, const int* first, double* face, const double* box, double* by);
}
