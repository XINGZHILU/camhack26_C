# Lightspeed Racing C++ - notes for agents

* Build: `cmake -S . -B build && cmake --build build -j`; tests: `ctest --test-dir build --output-on-failure`.
  macOS: SDL2 comes from Homebrew (`brew install sdl2`) when installed, otherwise CMake builds it.
* Port of the Python repo `XINGZHILU/camhack26`; keep behaviour, the wire protocol and the GLSL in
  `assets/shaders/` in sync with it. `src/physics`, `src/world`, `src/circuits` and `src/net` must not
  include SDL or OpenGL (they build into `lightspeed_core` / `lightspeed_net` and the server).
* Per-frame track lookups use `Track::project_near(x, z, hint)` with the body's `seg` hint; the global
  `project()` is a grid search. Avoid it in scenery loops too.
* Windows (MSYS2 UCRT64, see README): new GL 2.0+ functions must be added to `LS_GL_FUNCTIONS` in
  `src/render/gl.hpp`, and `<windows.h>` (via Asio/SDL) defines `near`/`far`/`min`/`max` macros, so avoid those names.
* The client needs a core-profile context (macOS only offers GL 2.1 otherwise); shaders are `#version 330 core`.
* Visual checks without input devices: `LIGHTSPEED_KEYS="100:escape,200:w" LIGHTSPEED_SCREENSHOT=out.bmp:300
  ./build/lightspeed --race quick` presses keys at the given frames, saves frame 300 and quits. On a VM
  with the Apple software renderer the game runs at only a few fps.
* The user may run their own server on the default port 50505: use another `--port` (e.g. 50611) for
  automated multiplayer runs and never kill processes you did not start.
* The normal-mode race HUD (position / item / shard widgets, jump and length-contraction cards, toggle chips, threat icons from `src/ui/icons.cpp`) is C++-only; `--testing` keeps the Python version's text layout.
* Audio is synthesised: `src/audio/synth*` and `music*` must not include SDL (they build into `lightspeed_audio` and are unit-tested); `audio/device.cpp` is the SDL side. The audio thread reads the `Mixer`, so change it only inside `Device::with`.
* Automated runs: `SDL_AUDIODRIVER=dummy` keeps them silent; `SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=out.raw` records the mix (float32 stereo, 48 kHz) for level checks.
* Circuits: `circuits::levels()` (index = position, sent over the network; only the first 3 exist in
  the Python game), `circuits::cups()` = 4 Grand Prix cups of 4 levels. `Level::branches` are alternate
  routes (`Track::add_branch`): `Projection::route` (-1 = main loop) / `bs`, laps still use main-loop `s`;
  use `wall_of`, `half_width_of`, `right_of`, `along` instead of the main-loop-only fields.
