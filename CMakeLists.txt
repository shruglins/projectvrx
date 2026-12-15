cmake_minimum_required(VERSION 3.16)
project(vrx C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

# Shared engine core: must compile without SDL / console SDK headers.
add_library(vrx_core
  engine/core/vrx_core.c
  engine/core/vrx_sim.c
  engine/math/fx32.c
  engine/math/fx_trig.c
  engine/math/fx_vec3.c
  engine/math/fx_mat3.c
  engine/physics/vrx_drivetrain.c
  engine/physics/vrx_physics.c
)
target_include_directories(vrx_core PUBLIC engine)
target_compile_options(vrx_core PRIVATE -Wall -Wextra -Werror)

# Minimal PC executable (S0 scope).
add_executable(vrx
  platforms/pc/main.c
)
target_link_libraries(vrx PRIVATE vrx_core)

# Automated test runner.
add_executable(vrx_tests
  tests/test_main.c
  tests/test_harness.c
  tests/test_harness_selftest.c
  tests/test_fixed.c
  tests/test_trig.c
  tests/test_vec3.c
  tests/test_mat3.c
  tests/test_vehicle.c
  tests/test_physics.c
  tests/test_suspension.c
  tests/test_scenarios.c
  tests/fp_ref.c
)
target_compile_options(vrx_tests PRIVATE -Wall -Wextra -Werror)
target_link_libraries(vrx_tests PRIVATE vrx_core)

enable_testing()
add_test(NAME vrx_tests COMMAND vrx_tests)
