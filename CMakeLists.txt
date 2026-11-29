cmake_minimum_required(VERSION 3.20)
project(LightspeedRacing LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(LIGHTSPEED_GAME "Build the game client (needs SDL2 and OpenGL)" ON)
option(LIGHTSPEED_TESTS "Build the unit tests" ON)

include(FetchContent)
FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
FetchContent_Declare(asio GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git GIT_TAG asio-1-30-2
                     GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(json asio)

# Engine independent: relativity, tracks, circuits, the simulation (no SDL / OpenGL).
add_library(lightspeed_core STATIC
  src/physics/relativity.cpp
  src/world/track.cpp
  src/world/sim.cpp
  src/world/motion.cpp
  src/world/world.cpp
  src/world/race.cpp
  src/circuits/base.cpp
  src/circuits/circuits.cpp
  src/circuits/meadow_speedway.cpp
  src/circuits/desert_canyon.cpp
  src/circuits/neon_city.cpp
  src/circuits/sunshine_circuit.cpp
  src/circuits/cowbell_meadows.cpp
  src/circuits/harbour_town.cpp
  src/circuits/aqua_park.cpp
  src/circuits/dune_raceway.cpp
  src/circuits/frost_peak.cpp
  src/circuits/volcano_rim.cpp
  src/circuits/palm_beach.cpp
  src/circuits/jungle_ruins.cpp
  src/circuits/skyline_night.cpp
  src/circuits/midnight_docks.cpp
  src/circuits/starlight_summit.cpp
  src/circuits/rainbow_road.cpp)
target_include_directories(lightspeed_core PUBLIC src)
if(MSVC)
  target_compile_options(lightspeed_core PUBLIC /W3 /D_USE_MATH_DEFINES)
else()
  target_compile_options(lightspeed_core PUBLIC -Wall -Wextra -Wno-unused-parameter)
endif()

# Multiplayer: newline-delimited JSON over TCP (wire compatible with the Python version).
add_library(asio_headers INTERFACE)
target_include_directories(asio_headers INTERFACE ${asio_SOURCE_DIR}/asio/include)
target_compile_definitions(asio_headers INTERFACE ASIO_STANDALONE ASIO_NO_DEPRECATED)
find_package(Threads REQUIRED)
add_library(lightspeed_net STATIC src/net/protocol.cpp src/net/server.cpp src/net/server_net.cpp src/net/client.cpp src/net/client_view.cpp)
target_link_libraries(lightspeed_net PUBLIC lightspeed_core nlohmann_json::nlohmann_json asio_headers Threads::Threads)
if(WIN32)
  target_link_libraries(lightspeed_net PUBLIC ws2_32 mswsock)
endif()

add_executable(lightspeed_server src/net/server_main.cpp)

# Synthesised sound effects and music; no SDL (the game plays it through an SDL audio device).
add_library(lightspeed_audio STATIC src/audio/synth.cpp src/audio/music.cpp)
target_link_libraries(lightspeed_audio PUBLIC lightspeed_core)
target_link_libraries(lightspeed_server PRIVATE lightspeed_net)

if(LIGHTSPEED_GAME)
  find_package(SDL2 CONFIG QUIET)
  if(NOT SDL2_FOUND)
    FetchContent_Declare(SDL2 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-2.30.9
                         GIT_SHALLOW TRUE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(SDL2)
  endif()
  find_package(OpenGL REQUIRED)
  add_executable(lightspeed
    src/main.cpp
    src/game.cpp
    src/game_view.cpp
    src/game_fx.cpp
    src/game_hud.cpp
    src/game_audio.cpp
    src/audio/device.cpp
    src/render/gl.cpp
    src/render/mesh.cpp
    src/render/scenery.cpp
    src/render/scenery_decor.cpp
    src/render/scenery_bodies.cpp
    src/ui/draw.cpp
    src/ui/hud.cpp
    src/ui/icons.cpp
    src/ui/menu.cpp
    src/ui/controller.cpp)
  add_dependencies(lightspeed lightspeed_server)  # --host starts it
  target_include_directories(lightspeed PRIVATE third_party)
  if(TARGET SDL2::SDL2main)
    target_link_libraries(lightspeed PRIVATE SDL2::SDL2main)  # before SDL2: it calls into it
  endif()
  target_link_libraries(lightspeed PRIVATE lightspeed_net lightspeed_audio SDL2::SDL2 OpenGL::GL)
  if(APPLE)
    target_compile_definitions(lightspeed PRIVATE GL_SILENCE_DEPRECATION)
  endif()
  # Shaders and fonts are looked up next to the executable.
  add_custom_command(TARGET lightspeed POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
                     ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:lightspeed>/assets)
endif()

if(LIGHTSPEED_TESTS)
  FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.7.1
                       GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(Catch2)
  enable_testing()
  add_executable(lightspeed_tests tests/test_relativity.cpp tests/test_sim.cpp tests/test_gameplay.cpp tests/test_multiplayer.cpp tests/test_audio.cpp)
  target_link_libraries(lightspeed_tests PRIVATE lightspeed_net lightspeed_audio Catch2::Catch2WithMain)
  include(Catch)
  catch_discover_tests(lightspeed_tests)
endif()
