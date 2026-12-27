// What a program that uses engine_view.h adds to a room: things of its own that move in it, and other eyes to see it through.
// Everything in here is called from the thread that draws.
#pragma once

#include <optional>

#include "embed/engine_view.h"
#include "engine/daylight.h"
#include "engine/effects.h"
#include "engine/look.h"
#include "engine/platform.h"
#include "engine/room.h"

namespace engine {

class Guest {
public:
  virtual ~Guest() = default;

  struct Place { Window& window; Room& room; Daylight& light; Look& look; Effects& effects; };
  /** All of the place stays until closing, which is called before any of it goes. */
  virtual void opened(const Place& place) = 0;
  virtual void closing() = 0;

  /** The room has other light now, in its files too. */
  virtual void relit() {}

  /** What it wants of a picture. */
  struct Seen {
    std::optional<Eye> eye;                       // from where, in place of the one that is flown around by hand
    int width = 0, height = 0;                    // how large the room is drawn, if not as large as the picture
    Look::After after;                            // what makes the picture of that
    bool changed = false;                         // something moved: draw it even if nothing else did
  };
  /** Before each one, `seconds` after the last. shape: how wide the picture is by how high. The input is not used elsewhere if it gives an eye. */
  virtual Seen frame(float seconds, const Input& input, int width, int height) = 0;
};

}  // namespace engine

/** As engine_view_start. The guest has to stay until engine_view_end. */
engine_view* engine_view_start_with(engine_told told, engine::Guest* guest);
