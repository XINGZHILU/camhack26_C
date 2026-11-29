# Lightspeed Racing (C++)

A C++20 port of [Lightspeed Racing](https://github.com/XINGZHILU/camhack26): a racing game where the speed of
light is only 100 units per second, so length contraction, time dilation, relativity of simultaneity,
aberration, Doppler shift and beaming are all part of the race.

The port keeps the Python version's gameplay, three circuits, HUD, pause menu, Xbox / PlayStation controller
support and command-line options. Its multiplayer protocol is the same newline-delimited JSON, so C++ and
Python clients and servers can race each other.

## Build

Needs CMake 3.20+ and a C++20 compiler. SDL2 is used from the system if found (`brew install sdl2`),
otherwise it is downloaded and built. nlohmann/json, Asio and Catch2 are fetched by CMake.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

`-DLIGHTSPEED_GAME=OFF` builds only the engine-independent core, the server and the tests (no SDL2/OpenGL).
The client uses an OpenGL 3.3 core context (4.1 on macOS); it is tested on macOS and should work on Linux.

## Run

```sh
./build/lightspeed                      # home screen
./build/lightspeed --race quick         # straight into a quick race (or --race gp)
./build/lightspeed --testing            # original HUD with the full physics panel
./build/lightspeed --host               # start a server here and join it
./build/lightspeed --join HOST[:PORT]   # join a server
./build/lightspeed --join K7QD          # join by room code (shown in the host's lobby; same Wi-Fi)
./build/lightspeed_server --port 50505  # headless server
```

Other options: `--name`, `--port`, `--laps`, `--c` (speed of light, 30-1000) and `--max-beta`.

## Controls

| Keyboard | Xbox | PlayStation | Action |
|---|---|---|---|
| W / S | RT / LT | R2 / L2 | gas / brake |
| A / D | left stick, D-pad | left stick, D-pad | steer |
| Space | A | Cross | use power-up; online: ready |
| Backspace | X | Square | back on track |
| C | Y | Triangle | camera |
| [ / ] | LB / RB | L1 / R1 | change c |
| R / V | D-pad up / down | D-pad up / down | relativistic / optical toggles |
| 1-5 | | | contraction, simultaneity, aberration, Doppler, beaming |
| H / G | View / R3 | Create / R3 | help / post-processing |
| Esc | Menu | Options | pause menu |

## Layout

| Directory | Contents |
|---|---|
| `src/physics/` | special relativity (boosts, observation, collisions) |
| `src/world/` | tracks, the simulation (`World`, cars, power-ups, races) and `LocalSession` |
| `src/circuits/` | one file per circuit, plus themes and terrain |
| `src/net/` | protocol, the authoritative 60 Hz server and the predicting client |
| `src/render/` | OpenGL wrapper, procedural meshes and scenery |
| `src/ui/` | text, HUD, menus and SDL2 controllers |
| `src/game*.cpp`, `src/main.cpp` | game loop, rendering passes and command line |
| `assets/` | GLSL shaders (relativistic world shader and post-processing) and the font |
| `tests/` | Catch2 tests |
