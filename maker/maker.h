/* Thinks up random rooms: which rooms a building has, where everything in it and around it goes, and how worn it is. The same number
   always gives the same room. Plain C, so that any language can use it; Python does so in the asset library's maker.py.
   maker_build makes all of it: triangles, light and files too.

   What goes wrong is told by maker_problem, for the thread that asked: then the others gave NULL, or 0. All texts are UTF-8. */
#ifndef MAKER_H
#define MAKER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Maker Maker;                       /* the ready made items, loaded once */
typedef struct MakerRoom MakerRoom;
typedef struct MakerDressed MakerDressed;

/* folder: the one with parts.json, tri.npy and node.npy. Make it before rooms are made on other threads; after that every thread
   can make its own, and it must stay until all rooms are freed. */
Maker* maker_new(const char* folder);
void maker_free(Maker* maker);
const char* maker_problem(void);

/* kind: "Workshop". seed: a number as text. The others may be NULL for any, see Wish in room.h. */
MakerRoom* maker_make(Maker* maker, const char* kind, const char* seed, const char* condition, const char* size, const char* clutter, const char* layout, const char* garden, const char* upkeep);
void maker_room_free(MakerRoom* room);
/* All about it in JSON, see about.cpp. It stays until the room is freed. */
const char* maker_room_json(const MakerRoom* room);
/* Where each of its items is: 12 numbers each, 3 rows of 4. Returns how many items. */
size_t maker_room_places(const MakerRoom* room, const double** places);
/* What its fitting started with: empty_room in fast.c takes the same. */
uint64_t maker_room_first(const MakerRoom* room);
uint64_t maker_room_last(const MakerRoom* room);  /* and where that went on to */

/* How the materials of a thing are made with this look, each a text like ["paint", ["name", ...], {...}]. lamp: 0 leaves lamps alone,
   1 turns them on, 2 off. colour: three numbers, or NULL for its own. */
MakerDressed* maker_dress(const Maker* maker, const char* name, int variant, const char* const* recipes, size_t many, int64_t look, int lamp, const double* colour, double power);
/* The same number of them, as one list in JSON. */
const char* maker_dressed_json(const MakerDressed* dressed);
void maker_dressed_free(MakerDressed* dressed);

/* Called with a text in JSON while a room is made: {"doing": "..."} now and then, {"done": seed, "condition", "points", "triangles", "materials", "seconds": [to put
   things in, to light it, all]} at the end, or {"failed": why}. {"rough": seed} comes before, if asked for: see below. It comes on the thread that asked, and the text is gone afterwards. */
typedef void (*MakerTold)(const char* message, void* user);
/* Makes a whole room, ready for a viewer, and writes it to a folder: room.json, room.bin and so on, see live.py in the asset library. The parts folder must
   hold fine.json, the fine_*.npy and the pictures, and lie next to the folder with the art. What was in the folder is replaced once all is written, if it was a room.
   It uses all cores, so make one at a time. rough: first write it in a rough light, some seconds in, and tell so. It can be opened from
   then on; when it is done light.bin, shade.bin, ground.bin and room.json have been replaced, and nothing else has. Until then room.json has "rough": true.
   told: may be NULL; user is handed on to it. The rest is as in maker_make. Returns 1, or 0 when it failed. */
int maker_build(Maker* maker, const char* folder, const char* kind, const char* seed, const char* condition, const char* size, const char* clutter, const char* layout, const char* garden,
                const char* upkeep, int rough, MakerTold told, void* user);

#ifdef __cplusplus
}
#endif
#endif
