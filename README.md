# Lightspeed Racing (C++)

A C++20 port of [Lightspeed Racing](https://github.com/XINGZHILU/camhack26): a racing game where the speed of
light is only 100 units per second, so length contraction, time dilation, relativity of simultaneity,
aberration, Doppler shift and beaming are all part of the race.

The port keeps the Python version's gameplay, three original circuits (plus 13 C++-only ones: 16 in four Grand Prix cups), HUD, pause menu, Xbox / PlayStation controller
support and command-line options. Its multiplayer protocol is the same newline-delimited JSON, so C++ and
Python clients and servers can race each other.

Sound effects and music are synthesised at runtime (no sample files): engines rev through the gears, day,
dusty and night circuits each have their own looping tune, and other cars' engines are heard like their light is seen, Doppler shifted
(higher approaching, lower receding, time dilation included) and beamed.

## Build

Needs CMake 3.20+ and a C++20 compiler. SDL2 is used from the system if found, otherwise it is downloaded
and built. nlohmann/json, Asio and Catch2 are fetched by CMake.

### macOS / Linux

```sh
brew install sdl2            # macOS (optional); Linux: e.g. sudo apt install libsdl2-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

### Windows (MSYS2 / MinGW-w64)

Install [MSYS2](https://www.msys2.org/), then in an MSYS2 shell install the UCRT64 toolchain and SDL2:

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja \
                   mingw-w64-ucrt-x86_64-SDL2
```

Build from the **MSYS2 UCRT64** shell, or from any shell (e.g. Git Bash) with `C:\msys64\ucrt64\bin` first
on `PATH`. The compiler, headers and SDL2 must all come from the same toolchain: mixing in another MinGW
(such as Strawberry Perl's) gives link errors like `undefined reference to nanosleep64`.

```sh
export PATH=/c/msys64/ucrt64/bin:$PATH      # not needed inside the UCRT64 shell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_COMPILER=C:/msys64/ucrt64/bin/gcc.exe -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe \
      -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Keep `C:\msys64\ucrt64\bin` on `PATH` when running `lightspeed.exe` too, so it finds `SDL2.dll` and the
GCC runtime DLLs (a missing or mismatched DLL shows up as exit code `0xc0000139`).

### Notes

`-DLIGHTSPEED_GAME=OFF` builds only the engine-independent core, the server and the tests (no SDL2/OpenGL).
The client uses an OpenGL 3.3 core context (4.1 on macOS). It is tested on macOS and Windows and should work
on Linux. On Windows the GL 2.0+ entry points are loaded at startup through `SDL_GL_GetProcAddress`.

## Run

```sh
./build/lightspeed                      # home screen
./build/lightspeed --race quick         # straight into a quick race (or --race gp)
./build/lightspeed --demo               # watch a third-person autoplay quick race
./build/lightspeed --demo --race gp     # watch autoplay through a Grand Prix
./build/lightspeed --cup 3               # Grand Prix: cup 1-4 (Photon, Lorentz, Doppler, Event Horizon)
./build/lightspeed --testing            # original HUD with the full physics panel
./build/lightspeed --host               # start a server here and join it
./build/lightspeed --join HOST[:PORT]   # join a server
./build/lightspeed --join K7QD          # join by room code (shown in the host's lobby; same Wi-Fi)
./build/lightspeed_server --port 50505  # headless server
```

Other options: `--name`, `--port`, `--laps`, `--c` (speed of light, 30-1000), `--max-beta` and `--mute`
(start with music and sound off).
In demo mode the car is driven by the autopilot in third-person view, with the HUD and minimap visible; press `[` / `]` (controller LB / RB) to switch maps.
During a **QUICK RACE**, press **T** to toggle autopilot on or off.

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
| M / N | | | music / sound effects on or off |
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
| `src/audio/` | synthesised sound effects, engines and music (no SDL), and the SDL audio output |
| `src/game*.cpp`, `src/main.cpp` | game loop, rendering passes and command line |
| `assets/` | GLSL shaders (relativistic world shader and post-processing) and the font |
| `tests/` | Catch2 tests |
