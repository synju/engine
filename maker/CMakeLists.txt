cmake_minimum_required(VERSION 3.24)
project(maker LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(simdjson REQUIRED)
set(ASSET_LIBRARY "${PROJECT_SOURCE_DIR}/../../asset-library" CACHE PATH "where fast/fast.c is")

# The fitting is the asset library's own, compiled just as there: the same numbers must come out of it.
add_library(fitting OBJECT fitting.c)
target_include_directories(fitting PRIVATE "${ASSET_LIBRARY}/fast")
target_compile_options(fitting PRIVATE -O3 -march=x86-64-v3 -fno-math-errno -Wall -Wno-unknown-pragmas)

# So are its light and the simpler copies of things for further away. Each is a file of its own, as in the asset library's fast.so.
find_package(OpenMP REQUIRED)
add_library(lighting OBJECT "${ASSET_LIBRARY}/fast/glow.c" "${ASSET_LIBRARY}/fast/coarse.c" "${ASSET_LIBRARY}/fast/light.c")
target_compile_options(lighting PRIVATE -O3 -march=x86-64-v3 -fno-math-errno)
target_link_libraries(lighting PRIVATE OpenMP::OpenMP_C)

# A digit that is rounded another way than in Python slowly makes another room: nothing is joined into one step, and sines are always
# asked of the C library, also those of numbers that are known beforehand.
add_library(maker SHARED maker.cpp about.cpp dice.cpp doors.cpp edges.cpp files.cpp garden.cpp ground.cpp layouts.cpp looks.cpp openings.cpp overhead.cpp parts.cpp
  plots.cpp roof.cpp room.cpp sheds.cpp value.cpp views.cpp walls.cpp workshop.cpp yard.cpp
  apart.cpp build.cpp building.cpp cut.cpp cut_inside.cpp cut_outside.cpp cut_sheds.cpp fine.cpp lawn.cpp leaves.cpp light.cpp many.cpp materials.cpp panes.cpp pieces.cpp
  refine.cpp scene.cpp sight.cpp solids.cpp store.cpp times.cpp $<TARGET_OBJECTS:fitting> $<TARGET_OBJECTS:lighting>)
target_compile_options(maker PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic -Wshadow -Wconversion -ffp-contract=off
  -fno-builtin-sin -fno-builtin-cos -fno-builtin-tan -fno-builtin-atan2 -fno-builtin-log>)
target_link_libraries(maker PRIVATE simdjson::simdjson OpenMP::OpenMP_CXX OpenMP::OpenMP_C m)
target_link_options(maker PRIVATE "LINKER:--version-script=${PROJECT_SOURCE_DIR}/maker.map" "LINKER:--no-undefined")
set_target_properties(maker PROPERTIES LINK_DEPENDS "${PROJECT_SOURCE_DIR}/maker.map")

# For an app that asks for rooms, see there.
add_executable(room_maker room_maker.cpp)
target_compile_options(room_maker PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
target_link_libraries(room_maker PRIVATE maker simdjson::simdjson)
