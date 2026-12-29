cmake_minimum_required(VERSION 3.24)
project(engine LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Release is fast, Debug also checks how the graphics card is used" FORCE)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)           # the engine also goes into a library that apps load

find_package(SDL3 REQUIRED)
find_package(Threads REQUIRED)
find_package(PNG REQUIRED)
find_package(simdjson REQUIRED)
find_library(TURBOJPEG turbojpeg REQUIRED)

find_program(GLSLC glslc REQUIRED)

# What is solid and what falls: Jolt 5.5.0, unchanged.
foreach(off ENABLE_ALL_WARNINGS INTERPROCEDURAL_OPTIMIZATION OVERRIDE_CXX_FLAGS GENERATE_DEBUG_SYMBOLS DEBUG_RENDERER_IN_DEBUG_AND_RELEASE
    PROFILER_IN_DEBUG_AND_RELEASE ENABLE_OBJECT_STREAM ENABLE_INSTALL JPH_ENABLE_VULKAN FLOATING_POINT_EXCEPTIONS_ENABLED)
  set(${off} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(third_party/jolt/Build third_party/jolt EXCLUDE_FROM_ALL SYSTEM)

# Fire, smoke and sparks: Effekseer 1.80.8, unchanged. How it is drawn is ours, see engine/effects.cpp; of its own drawing only what works out the corners.
set(EFFEKSEER ${PROJECT_SOURCE_DIR}/third_party/effekseer/src)
file(GLOB_RECURSE effekseer_sources ${EFFEKSEER}/Effekseer/*.cpp)
foreach(one RenderStateBase CommonUtils Renderer Renderer_Impl)
  list(APPEND effekseer_sources ${EFFEKSEER}/EffekseerRendererCommon/EffekseerRendererCommon/EffekseerRenderer.${one}.cpp)
endforeach()
add_library(effekseer STATIC EXCLUDE_FROM_ALL ${effekseer_sources} ${EFFEKSEER}/EffekseerRendererCommon/EffekseerRendererCommon/VertexBuffer.cpp ${EFFEKSEER}/EffekseerRendererCommon/EffekseerRendererCommon/ModelLoader.cpp)
target_include_directories(effekseer SYSTEM PUBLIC ${EFFEKSEER}/Effekseer ${EFFEKSEER}/EffekseerRendererCommon)
target_compile_options(effekseer PRIVATE -w)

# The shaders become part of the engine, so there are no files to look for when it runs.
set(SHADERS solid_moved.vert surface_moved.vert mark.vert mark.frag points.vert points.frag grid.vert grid.frag full.vert solid.vert solid.frag far.frag unfold.frag light.frag surface.vert lawn.vert outside.frag
  roughen.frag early.frag shadows.frag calm.frag creases.frag even.frag plainly.frag mist.frag effect.vert effect.frag shrink.frag finish.frag smooth.frag larger.frag
  piece.vert piece.frag backdrop.frag button.frag panel.vert panel.frag)
set(SHADERS_MADE)
set(SHADER_PARTS engine/shaders/scene.glsl engine/shaders/common.glsl engine/shaders/lens.glsl
  engine/shaders/shadows.glsl engine/shaders/lamps.glsl engine/shaders/folded.glsl engine/shaders/swayed.glsl engine/shaders/placed.glsl engine/shaders/points.glsl)
file(MAKE_DIRECTORY ${PROJECT_BINARY_DIR}/shaders)
foreach(shader ${SHADERS})
  set(made ${PROJECT_BINARY_DIR}/shaders/${shader}.inc)
  add_custom_command(OUTPUT ${made} DEPENDS engine/shaders/${shader} ${SHADER_PARTS}
    COMMAND ${GLSLC} -O -Werror -mfmt=num -o ${made} ${PROJECT_SOURCE_DIR}/engine/shaders/${shader})
  list(APPEND SHADERS_MADE ${made})
endforeach()

# Each way a surface is drawn is a program of its own, in the order of enum class Surface in layouts.h. Then all again, LEAN: they
# only read shadows that were worked out before. Code that is there but never runs still slows a program down.
set(SURFACES SCAN SCAN,LOOSE SCAN,ROWS SCAN,ROWS,UPRIGHT SCAN,TILES SCAN,DIAMONDS PLAIN LEAF=1 LEAF=2 LEAF=3 PAINT BOARD ART WORN GLASS GLASS,THROUGH LAWN)
set(lean ${SURFACES})
list(TRANSFORM lean APPEND ",LEAN")
list(APPEND SURFACES ${lean})
# And what can move, in the order of MOVING in look.cpp.
foreach(one SCAN PLAIN PAINT BOARD ART WORN GLASS "GLASS,THROUGH")
  list(APPEND SURFACES "${one},MOVES")
endforeach()
set(all "")
set(list "")
set(number 0)
foreach(surface ${SURFACES})
  string(REPLACE "," ";-D" flags "-D${surface}")
  set(made ${PROJECT_BINARY_DIR}/shaders/surface_${number}.inc)
  add_custom_command(OUTPUT ${made} DEPENDS engine/shaders/surface.frag ${SHADER_PARTS}
    COMMAND ${GLSLC} -O -Werror -mfmt=num ${flags} -o ${made} ${PROJECT_SOURCE_DIR}/engine/shaders/surface.frag)
  list(APPEND SHADERS_MADE ${made})
  string(APPEND all "constexpr std::uint32_t SURFACE_${number}[] = {\n#include \"shaders/surface_${number}.inc\"\n};\n")
  string(APPEND list "SURFACE_${number}, ")
  math(EXPR number "${number} + 1")
endforeach()
file(CONFIGURE OUTPUT ${PROJECT_BINARY_DIR}/shaders/surfaces.inc CONTENT "${all}const std::span<const std::uint32_t> SURFACES[] = {${list}};\n" @ONLY)

add_library(engine engine/platform.cpp engine/camera.cpp engine/grid.cpp engine/image.cpp engine/press.cpp
  engine/layouts.cpp engine/stored_room.cpp engine/room.cpp engine/daylight.cpp engine/lawn.cpp engine/look.cpp engine/solid.cpp engine/movers.cpp engine/cloud.cpp engine/effects.cpp engine/model.cpp engine/around.cpp
  engine/noise.cpp engine/machine.cpp engine/orbit.cpp engine/studio.cpp engine/button.cpp engine/panel.cpp engine/pen.cpp engine/asking.cpp ${SHADERS_MADE})
target_include_directories(engine PUBLIC ${PROJECT_SOURCE_DIR} PRIVATE ${PROJECT_BINARY_DIR})
set_source_files_properties(engine/solid.cpp PROPERTIES COMPILE_OPTIONS -fno-rtti)       # as Jolt is built itself
target_link_libraries(engine PRIVATE Jolt effekseer SDL3::SDL3 PNG::PNG simdjson::simdjson ${TURBOJPEG} Threads::Threads)
target_compile_options(engine PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wshadow -Wconversion>)

add_executable(viewer viewer/main.cpp)
target_link_libraries(viewer PRIVATE engine)
target_compile_options(viewer PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wshadow -Wconversion>)

# The model viewer has two halves. The window stays open; what it shows is a library that it swaps for a newer one. What both need from
# platform.cpp is only in the window, and the library has the rest. They only go together if both were made with the same platform.h.
file(SHA256 ${PROJECT_SOURCE_DIR}/engine/platform.h platform)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS engine/platform.h)
set_source_files_properties(viewer/model.cpp viewer/model_show.cpp PROPERTIES COMPILE_DEFINITIONS "PLATFORM=\"${platform}\"")
add_custom_target(shaders DEPENDS ${SHADERS_MADE})
add_library(model_show SHARED viewer/model_show.cpp engine/machine.cpp engine/studio.cpp engine/orbit.cpp engine/button.cpp engine/panel.cpp engine/switches.cpp engine/pen.cpp engine/asking.cpp engine/noise.cpp engine/image.cpp)
target_include_directories(model_show PRIVATE ${PROJECT_SOURCE_DIR} ${PROJECT_BINARY_DIR})
target_link_libraries(model_show PRIVATE PNG::PNG simdjson::simdjson ${TURBOJPEG} Threads::Threads)
target_compile_options(model_show PRIVATE $<$<CXX_COMPILER_ID:GNU>:-fno-gnu-unique>)
set_target_properties(model_show PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
add_dependencies(model_show shaders engine)
add_executable(model_viewer viewer/model.cpp engine/platform.cpp)
target_include_directories(model_viewer PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(model_viewer PRIVATE SDL3::SDL3 Threads::Threads ${CMAKE_DL_LIBS})
set_target_properties(model_viewer PROPERTIES ENABLE_EXPORTS ON)
add_dependencies(model_viewer model_show)
foreach(half model_show model_viewer)
  target_compile_options(${half} PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wshadow -Wconversion>)
endforeach()

# For apps with a window of their own, in any language: see embed/engine_view.h.
add_library(engine_view SHARED embed/engine_view.cpp)
target_link_libraries(engine_view PRIVATE engine Threads::Threads)
set_target_properties(engine_view PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
target_compile_options(engine_view PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wshadow -Wconversion>)
