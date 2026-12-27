# Rules for the engine

The plan, step by step: `~/Projects/neural-networks/drone-nn/plan.md`. How the picture is made: `techstack.md` next to it.

- **It knows nothing about drones** or any one game. What only drone-nn needs stays in drone-nn.
- **Only `engine/platform.cpp` talks to the system**: SDL3, windows, files, controller, sound, graphics card. Everything else goes through `platform.h`.
- **It needs no Python, Blender or web page** to run.
- **PC first.** Nothing is tuned for consoles or Android now, but nothing may stand in their way.
- **Detail is a setting**, never fixed in the code: how sharp, how far, how many.
- **Never wait for a whole world.** Loading and making run in the background, nearest first, rough before fine, a little per frame.
  Nothing in the engine may need everything to be there first. What is solid is there before it can be reached.
- **Same number, same world**, everywhere, whatever order it came in.
- **Piece by piece.** One piece is put to use before the next one starts.
- **No tests** unless the user asked for one and approved it, or to find the cause of something that is broken. Building without warnings is not a test.
