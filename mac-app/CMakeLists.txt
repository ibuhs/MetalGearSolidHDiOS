# Windowed macOS build of the translated games. stage.py copies this file and the sources into the
# staging directory, next to the manifests and generated code, and that directory is the source tree.

cmake_minimum_required(VERSION 3.25)
project(mgshd LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(rexglue 0.13.1 REQUIRED CONFIG)
rexglue_project(mgshd OUTPUT_DIR generated/default)

add_executable(mgshd src/main.cpp src/input_script.cpp src/game_fixes.cpp src/title_switch.cpp)
rexglue_setup_target(mgshd)
# input_script.cpp drives a virtual SDL gamepad; SDL3 comes with the SDK.
target_link_libraries(mgshd PRIVATE "${rexglue_DIR}/../../libSDL3.dylib" objc "-framework Foundation")

# The three games, each a library of its own (title_switch.h). Only <game>_image is exported: the
# function names repeat the menu's.
rexglue_recomp_options(recomp_options recomp_optimized)
foreach (game IN ITEMS mgs2 mgs3 mgspw)
  include(generated/${game}/sources.cmake)
  add_library(${game} SHARED ${GENERATED_SOURCES} src/game_fixes_${game}.cpp src/title_switch.cpp)
  set_target_properties(${game} PROPERTIES CXX_VISIBILITY_PRESET hidden
    BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@loader_path")
  target_include_directories(${game} PRIVATE generated/${game} src)
  target_compile_options(${game} PRIVATE ${recomp_options} -fno-char8_t -fno-strict-aliasing)
  target_precompile_headers(${game} PRIVATE generated/${game}/${game}_pch.h)
  target_link_options(${game} PRIVATE "LINKER:-exported_symbol,_${game}_image")
  target_link_libraries(${game} PRIVATE rex::sdk)
  target_link_libraries(mgshd PRIVATE ${game})
endforeach ()

# Opening any level by name, for tests (stage_command.h).
target_sources(mgs2 PRIVATE src/stage_command_mgs2.cpp)
target_sources(mgs3 PRIVATE src/stage_command_mgs3.cpp)
target_sources(mgspw PRIVATE src/debug_log_mgspw.cpp src/stage_command_mgspw.cpp)

# The two MSX games inside Metal Gear Solid 3: DLLs the runtime loads by name.
foreach (module IN ITEMS mg1 mg2)
  include(generated/${module}/sources.cmake)
  add_library(mgs3_${module} SHARED ${GENERATED_SOURCES})
  set_target_properties(mgs3_${module} PROPERTIES CXX_VISIBILITY_PRESET hidden
    BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@loader_path")
  target_include_directories(mgs3_${module} PRIVATE generated/${module})
  target_compile_options(mgs3_${module} PRIVATE ${recomp_options} -fno-char8_t -fno-strict-aliasing)
  target_precompile_headers(mgs3_${module} PRIVATE generated/${module}/${module}_pch.h)
  target_link_libraries(mgs3_${module} PRIVATE rex::sdk)
  add_dependencies(mgshd mgs3_${module})
endforeach ()
