// Noise for the shaders: dirt, wear and clouds are made of it.
#pragma once

#include "engine/platform.h"

namespace engine {

/** Noise the way Blender makes it, as a repeating block of 32 cells, so a surface only has to look it up. */
Texture makeNoise(Window& window);

}  // namespace engine
