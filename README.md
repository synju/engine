# Engine

How to set it all up, and how to contribute: [CONTRIBUTING.md of drone-nn](https://github.com/synju/drone-nn/blob/main/CONTRIBUTING.md).

Our own game engine, in C++. It has no name yet. The plan: `~/Projects/neural-networks/drone-nn/plan.md`.

## What is where

- `engine/` - the engine itself, a library that drone-nn and games use
  - `platform` - window, mouse, keys, controller, files and graphics card. The only part that knows SDL3
  - `maths`, `camera` - places and directions, where one looks from, and flying it around by hand
  - `grid` - a floor of lines to steer by
  - `room` - a room that comes in while you are in it: nearest and largest first, rough before fine
  - `stored_room` - reads the rooms the asset library's room maker writes, a piece at a time
  - `daylight` - time of day, weather, lamps that flicker or fade, and eyes that get used to it: only numbers
  - `look` - puts the picture together: light, shadows, reflections, glass, weather, final colours
  - `machine` - a thing of hard parts on joints and cogs, such as a droid; its sections can be replaced while it is shown
  - `studio` - four soft lamps on grey, to look at one machine
  - `orbit` - turning a thing around with the mouse
  - `noise` - what dirt, wear and clouds are made of
  - `lawn` - grass, blade by blade around you
  - `layouts` - where the bricks, boards and tiles are in the scanned pictures
  - `image` - reads JPG and PNG, writes PNG
  - `shaders/` - what runs on the graphics card, built into the engine
- `viewer/` - windows to look at what the engine draws: `viewer` for rooms, `model_viewer` for a machine
- `embed/` - the engine inside another app: it draws on a thread of its own and the app shows its pictures. Plain C, see `engine_view.h`

## Build and start

It needs CMake, Ninja, a C++20 compiler, SDL3, glslc (shaderc), libjpeg-turbo, libpng and simdjson.

```bash
cmake -S ~/Projects/engine -B ~/Projects/engine/build -G Ninja && cmake --build ~/Projects/engine/build
```

```bash
~/Projects/engine/build/viewer
```

With a room in it: the folder of the room, then that of the scanned pictures. This takes the newest room the app has made:

```bash
~/Projects/engine/build/viewer "$(ls -td ~/Projects/neural-networks/drone-nn/shuffled/*/ | head -1)" ~/Projects/asset-library/textures
```

Added to that, in any order:

- `--time morning`: or midday, overcast, sunset, dusk, night-bulbs, night-strips, work-light, moonlight, street-light
- `--weather rain`: or clear, clouds, light-drizzle, drizzle, light-rain, heavy-rain, insane-rain, fog, banks
- `--lamps flicker`: or steady, dim, fade, dark, storm
- `--at x,y,z` and `--look x,y,z`: where from, and to what
- `--size 1600x1000`
- `--picture file.png`: draws one finished picture without a window, saves it and stops

For finding mistakes, add `-DCMAKE_BUILD_TYPE=Debug` to the first command: the graphics driver then says what we do wrong,
if the Vulkan validation layers are installed.

## Looking at a machine

```bash
~/Projects/engine/build/model_viewer ~/Projects/asset-library/droids/parts/hask --joint neck:z:-70:70
```

- Middle mouse button: turns it. With Shift: moves it. The wheel: nearer and further away
- A and D: turn the joint named with `--joint`. W and S, Q and E, arrows up and down, arrows left and right: the next four, which a model can name itself (`joints` in its `.part` file). R: back to the start. F: full screen
- It has two halves: `viewer/model.cpp` is the window and stays open, `viewer/model_show.cpp` is all the rest (`libmodel_show.so`). When that is built anew it is swapped in the open window, with the same view. Only a change of `engine/platform.h` or `.cpp` needs the window opened again
- The panel at the left top: sliders for the joints that have a `name` in the `.part` file, under their `group`, which folds
- Under the sliders: the versions of the model, if its folder has numbered folders in it. A new one is shown at once if the newest was being looked at.
  A click with the right button on one is for renaming it (the file `name` in its folder) and deleting it (to the trash of the desktop).
  They can be dragged into another order (the file `order` beside them)
- The button at the right bottom: the camera goes round the model, as if it were on display. Click again to stop
- A section whose file changes is swapped in while it runs, and lights up for a moment
- `--picture file.png --from yaw,pitch --near 2 --turned 40,0,30`: one picture without a window

## Flying around

- Hold the right mouse button: the mouse looks, W A S D fly, E or Space up, Q or Control down
- Shift: faster. The wheel, while the button is held: changes the speed
- Controller: left stick flies, right stick looks, right trigger up, left trigger down, A faster
- T: the next time of day. R: the next weather
- F: full screen
