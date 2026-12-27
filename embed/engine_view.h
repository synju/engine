/* The engine inside another app: it draws on a thread of its own, without a window, and the app shows its pictures wherever
 * it likes. Plain C, so any language can use it. Every function may be called from any thread and returns at once, but
 * engine_view_end, which waits until the drawing has stopped. */
#pragma once

#include <stdint.h>

#if defined(_WIN32)
#define ENGINE_VIEW __declspec(dllexport)
#else
#define ENGINE_VIEW __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct engine_view engine_view;

/* What it tells, from its own thread. READY: one is in the room now, the rest comes in while one looks. FAILED: words is why. WRONG: as well, but only of an effect; the rest goes on. */
enum { ENGINE_PICTURE = 0, ENGINE_READY = 1, ENGINE_FAILED = 2, ENGINE_WRONG = 3 };
typedef void (*engine_told)(int what, const char* words);

/* Keys, added up. */
enum { ENGINE_AHEAD = 1, ENGINE_BACK = 2, ENGINE_LEFT = 4, ENGINE_RIGHT = 8, ENGINE_UP = 16, ENGINE_DOWN = 32, ENGINE_FAST = 64 };

ENGINE_VIEW engine_view* engine_view_start(engine_told told);
ENGINE_VIEW void engine_view_end(engine_view* view);

/* Another room, in the light last asked for. For the folders see StoredRoom. */
ENGINE_VIEW void engine_view_open(engine_view* view, const char* folder, const char* textures);
/* The files of the room that is open have better light by now, see maker_build: it fades to that, without opening it again. */
ENGINE_VIEW void engine_view_relit(engine_view* view);
/* time: by its name; one the room does not have, such as "", is the room's own. weather: clear, clouds, light-drizzle, drizzle,
   light-rain, rain, heavy-rain, insane-rain, fog, banks. */
ENGINE_VIEW void engine_view_light(engine_view* view, const char* time, const char* weather);
/* kind: steady, flicker, dim, fade, dark, storm. evening: see Daylight::lamps. */
ENGINE_VIEW void engine_view_lamps(engine_view* view, const char* kind, int evening);
/* Plays an effect once in the room that is open: an .efkefc file, see engine/effects.h. Where, in m, how far it is turned round
   the upright, in radians, how large, and how bright its white is, in cd/m2: a wood fire is some 4000 (an estimate). */
ENGINE_VIEW void engine_view_effect(engine_view* view, const char* file, float x, float y, float z, float turned, float size, float bright);
/* How much detail there is: 0 low, 1 medium, 2 high, which it starts with. An open room is loaded again, seen from the same place. */
ENGINE_VIEW void engine_view_detail(engine_view* view, int detail);
/* How long the graphics card works on a picture, in ms, and how much of its memory is in use, in MB. */
ENGINE_VIEW void engine_view_figures(engine_view* view, float* time, int* memory);
/* How large the pictures are to be, in dots. */
ENGINE_VIEW void engine_view_size(engine_view* view, int width, int height);
/* Draws nothing for now; what is loaded stays. */
ENGINE_VIEW void engine_view_rest(engine_view* view, int on);
/* What the person does. looking: only then do the keys and the mouse work. The movements are those since the last call. */
ENGINE_VIEW void engine_view_input(engine_view* view, int looking, int keys, float right, float down, float wheel);
/* The newest picture: blue, green, red and an unused byte for each dot, the top row first. It stays as it is until the next
 * call. The next one is only drawn once this one was asked for. Gives 0 while there is none yet, 1 for the one
 * it gave before, 2 for a new one. */
ENGINE_VIEW int engine_view_picture(engine_view* view, const uint8_t** dots, int* width, int* height, int* moving);

#ifdef __cplusplus
}
#endif
