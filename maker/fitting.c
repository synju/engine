/* The fitting itself is the asset library's own fast.c, as it is. Only this is added: where its dice are, so that another
   room can go on throwing from there. */
#include "fast.c"

uint64_t dice_of(const Room *r) { return r->dice; }
