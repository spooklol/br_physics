cmake_minimum_required(VERSION 3.21)
project(br_physics
  VERSION 0.1.0
  LANGUAGES C)

option(BR_PHYSICS_BUILD_TOOLS "Build br_import and br_run" ${PROJECT_IS_TOP_LEVEL})
option(BR_PHYSICS_BUILD_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Bit-identical results depend on the compiler doing the float math exactly as
# written: no fused multiply-add, no reordering, no x87 excess precision.
add_library(br_physics_options INTERFACE)
if(MSVC)
  target_compile_options(br_physics_options INTERFACE /fp:precise)
else()
  include(CheckCCompilerFlag)
  target_compile_options(br_physics_options INTERFACE -ffp-contract=off -fno-fast-math)
  check_c_compiler_flag(-fexcess-precision=standard BR_PHYSICS_HAS_EXCESS_PRECISION)
  if(BR_PHYSICS_HAS_EXCESS_PRECISION)
    target_compile_options(br_physics_options INTERFACE -fexcess-precision=standard)
  endif()
endif()

add_library(br_physics
  src/br_sim.c
  src/br_import.c
  src/br_data.c)
add_library(br_physics::br_physics ALIAS br_physics)
set_target_properties(br_physics PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
target_link_libraries(br_physics PRIVATE br_physics_options)
# Users include "br_physics/br_sim.h"; the sources include "br_sim.h".
target_include_directories(br_physics
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/br_physics ${CMAKE_CURRENT_SOURCE_DIR}/libs/stb)
if(NOT MSVC)
  # The importer (with stb inside it) is kept as FrameTee-BR builds it, without the extra warnings.
  set_source_files_properties(src/br_sim.c src/br_data.c PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
  find_library(BR_PHYSICS_LIBM m)
  if(BR_PHYSICS_LIBM)
    target_link_libraries(br_physics PUBLIC ${BR_PHYSICS_LIBM})
  endif()
endif()

if(BR_PHYSICS_BUILD_TOOLS)
  add_executable(br_import tools/br_import_cli.c)
  add_executable(br_run tools/br_run.c)
  foreach(tool br_import br_run)
    set_target_properties(${tool} PROPERTIES C_STANDARD 11)
    target_link_libraries(${tool} PRIVATE br_physics br_physics_options)
  endforeach()
endif()

if(BR_PHYSICS_BUILD_TESTS)
  enable_testing()
  add_executable(br_physics_smoke tests/smoke.c)
  set_target_properties(br_physics_smoke PROPERTIES C_STANDARD 11)
  target_link_libraries(br_physics_smoke PRIVATE br_physics br_physics_options)
  add_test(NAME smoke COMMAND br_physics_smoke ${CMAKE_CURRENT_BINARY_DIR})
endif()
