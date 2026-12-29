cmake_minimum_required(VERSION 3.16)
project(renfs95 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra -O2 -fwrapv)

# SDL2 discovery (pkg-config first, then CMake config package)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(SDL2 QUIET sdl2)
endif()
if(NOT SDL2_FOUND)
  find_package(SDL2 QUIET)
endif()
if(NOT SDL2_FOUND)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../renfs/third_party/SDL2/include" AND EXISTS "/usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0")
    set(SDL2_FOUND TRUE)
    set(SDL2_INCLUDE_DIRS
      "${CMAKE_CURRENT_SOURCE_DIR}/../renfs/third_party/SDL2/include"
      "${CMAKE_CURRENT_SOURCE_DIR}/../renfs/third_party/SDL2/include/SDL2")
    set(SDL2_LDFLAGS "/usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0")
    set(SDL2_CFLAGS_OTHER "")
  else()
    find_package(SDL2 REQUIRED)
  endif()
endif()

add_executable(renfs95
  src/main.c
  src/files.c
  src/import.c
  src/unpack.c
  src/fsh.c
  src/video.c
  src/fe.c
  src/audio.c
  src/sndlib.c
  src/racesnd.c
  src/racekeys.c
  src/pause.c
  src/session.c
  src/standings.c
  src/racemenu.c
  src/replay.c
  src/ff.c
  src/ffdev.c
  src/eacs.c
  src/tgv.c
  src/movie.c
  src/sound.c
  src/config.c
  src/font.c
  src/menu.c
  src/mainmenu.c
  src/showcase.c
  src/trackrec.c
  src/options.c
  src/audioopt.c
  src/gfxopt.c
  src/ctrlopt.c
  src/loadsave.c
  src/newfeat.c
  src/credits.c
  src/joystick.c
  src/smooth.c
  src/raster.c
  src/poly.c
  src/road.c
  src/roaddraw.c
  src/sky.c
  src/skid.c
  src/view.c
  src/car.c
  src/camera.c
  src/dash.c
  src/hud.c
  src/race.c
  src/model.c
  src/cardraw.c
  src/polyfill.c
  src/drive.c
  src/crash.c
  src/smoke.c
  src/timing.c
  src/opponent.c
  src/collide.c
  src/track.c
  src/exe.c
  src/trackinfo.c
  src/racepal.c
  src/trackfam.c
)

if(SDL2_FOUND AND DEFINED SDL2_LDFLAGS AND NOT SDL2_LDFLAGS STREQUAL "")
  target_include_directories(renfs95 PRIVATE ${SDL2_INCLUDE_DIRS})
  target_compile_options(renfs95 PRIVATE ${SDL2_CFLAGS_OTHER})
  target_link_libraries(renfs95 PRIVATE ${SDL2_LDFLAGS})
elseif(TARGET SDL2::SDL2)
  target_link_libraries(renfs95 PRIVATE SDL2::SDL2)
  if(TARGET SDL2::SDL2main AND WIN32)
    target_link_libraries(renfs95 PRIVATE SDL2::SDL2main)
  endif()
else()
  target_include_directories(renfs95 PRIVATE ${SDL2_INCLUDE_DIRS})
  target_link_libraries(renfs95 PRIVATE ${SDL2_LIBRARIES})
endif()

if(WIN32)
  target_link_libraries(renfs95 PRIVATE comdlg32 shell32 ole32 user32 gdi32)
else()
  target_link_libraries(renfs95 PRIVATE m)
endif()

if(APPLE)
  target_link_libraries(renfs95 PRIVATE objc)
endif()

add_custom_target(renfs_version
  COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR} -DOUT=${CMAKE_CURRENT_BINARY_DIR}/renfs_version.h
          -P ${CMAKE_CURRENT_SOURCE_DIR}/version.cmake
  BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/renfs_version.h)
add_dependencies(renfs95 renfs_version)
target_include_directories(renfs95 PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
