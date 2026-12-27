// Between the two halves of the model viewer: model.cpp has the window and stays, model_show.cpp has all the rest and is swapped
// while the window is open.
#pragma once

#include <string>
#include <vector>

#include "engine/platform.h"

/** What is left to do when it comes back. */
enum class After { Closed, Newer, Failed };

/** Shows the model until the window is closed or newer() says there is something newer. Then words are what the next one needs to go
 *  on from the same view. */
using ShowModel = After(engine::Window& window, std::vector<std::string>& words, bool (*newer)());
/** What the library gives, as `half`. platform: what the engine/platform.h it was made with looked like; another one than the window's
 *  can't be used with that window. */
struct Half { const char* platform; ShowModel* show; };
