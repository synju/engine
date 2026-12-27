// What we use of the asset library's fast.c: fitting things into a room. What each does is written there.
#pragma once

#include <cstdint>

extern "C" {
struct FastRoom;                                  // "Room" there
int add_shape(const float* tri, const void* node, const double* low, const double* high, const double* foot, const double* level, int levels);
FastRoom* new_room();
void free_room(FastRoom* r);
void empty_room(FastRoom* r, std::uint64_t seed);
void set_room(FastRoom* r, double wide, double deep, double high, double under, int joists);
int add_wall(FastRoom* r, const double* row);
int add_solid(FastRoom* r, const double* box);
int set_yard(FastRoom* r, const double* yard, const double* inside, int count);
void set_area(FastRoom* r, const double* area);
int put(FastRoom* r, int shape, const double* m, int taken);
void on_wall(const FastRoom* r, int k, double x, double z, double out, double* m);
void keep_clear(FastRoom* r, int k, double x, double z, double wide, double tall, double out);
int walk(FastRoom* r, const double* from, const double* goal, int goals, double half, int mark);
void undo(FastRoom* r);
int against_wall(FastRoom* r, int shape, std::uint64_t walls, double near, double spread, double corner, double careless, int careful, int tries);
int on_floor(FastRoom* r, int shape, const double* near, double edge, int careful, int tries);
int stand(FastRoom* r, int shape, double x, double y, double degrees);
int on_top(FastRoom* r, int shape, int host, int face, int want, int tries);
int hang(FastRoom* r, int shape, double low, double high, std::uint64_t walls, double near, double spread, int tries);
int from_ceiling(FastRoom* r, int shape, int edge, int tries);
int wall_of(const FastRoom* r);
double along_of(const FastRoom* r);
int pieces(const FastRoom* r);
void places(const FastRoom* r, double* m, int* shape);
std::uint64_t dice_of(const FastRoom* r);
void put_many(FastRoom* r, const double* base, const double* row, int count);
double crowding(const FastRoom* r, const double* spot, double reach);
int in_wall(const FastRoom* r, const double* spot, double reach);
void rays(const FastRoom* r, const double* from, const double* way, int count, double limit, double* far);
void mow(const double* flat, int many, const double* x, const double* y, int wide, int high, double side, unsigned char* bare);
}
