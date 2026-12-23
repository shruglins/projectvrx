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
  engine/core/vrx_determinism.c
  engine/math/fx32.c
  engine/math/fx_trig.c
  engine/math/fx_vec3.c
  engine/math/fx_mat3.c
  engine/physics/vrx_car_params.c
  engine/physics/vrx_car_tune.c
  engine/physics/vrx_drivetrain.c
  engine/physics/vrx_physics.c
  engine/physics/vrx_barrier.c
  engine/physics/vrx_contact.c
  engine/world/vrx_track.c
  engine/world/vrx_track_mesh.c
  engine/world/vrx_scenery.c
  engine/world/vrx_raised.c
  engine/world/track_circuit_v1.c
  engine/world/track_offroad_8.c
  engine/world/track_sidewinder.c
  engine/world/track_maple_valley.c
  engine/world/track_trial_mountain.c
  engine/world/track_big_dukes.c
  engine/world/vrx_circuits.c
  engine/world/vrx_weather.c
  engine/world/props_maple_valley.c
  engine/world/props_test_circuit.c
  engine/world/props_trial_mountain.c
  engine/world/vrx_props.c
  engine/world/vrx_lap.c
  engine/ai/vrx_line.c
  engine/ai/vrx_opponent.c
  engine/ai/vrx_race.c
  engine/ai/vrx_replay.c
  engine/ai/vrx_ghost.c
  engine/ai/vrx_two.c
  engine/career/vrx_career.c
  engine/career/vrx_records.c
  engine/core/vrx_options.c
)
target_include_directories(vrx_core PUBLIC engine)
target_compile_options(vrx_core PRIVATE -Wall -Wextra -Werror)

# Portable render core (S3a, D-S3-1..3): small3dlib framebuffer path.
# SDL-free, no heap, headless - linked into vrx_tests on every platform
# (suite 10, D-S3-3). Single-TU rule: engine/graphics/vrx_render.c is
# the ONLY file that includes third_party/small3dlib/small3dlib.h.
add_library(vrx_render
  engine/graphics/vrx_render.c
  engine/graphics/vrx_overlay.c
  engine/graphics/vrx_scene.c
  engine/graphics/vrx_shadow.c
  engine/graphics/vrx_palette.c
  engine/graphics/vrx_night.c
  engine/graphics/vrx_night_pixels.c
  engine/graphics/vrx_rain.c
  engine/graphics/vrx_quads.c
  engine/graphics/vrx_road_quads.c
  engine/graphics/vrx_road_marks.c
  engine/graphics/vrx_object_quads.c
  engine/graphics/vrx_prop_quads.c
  engine/graphics/vrx_car_mesh_autobahn.c
  engine/graphics/vrx_car_models.c
  engine/graphics/vrx_camera.c
  engine/graphics/vrx_camera_fx.c
  engine/graphics/vrx_camera_mode.c
  engine/graphics/vrx_camera_top.c
  engine/graphics/vrx_tv_camera.c
  engine/graphics/vrx_camera_top_fx.c
  engine/graphics/vrx_overview_fx.c
  engine/graphics/vrx_overview_camera.c
  engine/graphics/vrx_hud.c
  engine/graphics/vrx_hud_panel.c
  engine/graphics/vrx_hud_digits.c
  engine/graphics/vrx_font.c
  engine/graphics/vrx_hud_values.c
  engine/graphics/vrx_debug_view.c
  engine/graphics/vrx_menu.c
  engine/graphics/vrx_menu_career.c
  engine/graphics/vrx_menu_records.c
  engine/graphics/vrx_menu_two.c
  engine/graphics/vrx_pause.c
  engine/graphics/vrx_menu_render.c
  engine/graphics/vrx_show.c
)
target_include_directories(vrx_render PUBLIC engine)
target_include_directories(vrx_render PRIVATE third_party/small3dlib)
target_compile_options(vrx_render PRIVATE -Wall -Wextra -Werror)
# S3b-3 (D-S3-18): the render core reads the v1 track singleton and the
# road-mesh builder (engine/world) - read-only, engine-internal coupling.
target_link_libraries(vrx_render PUBLIC vrx_core)

# Sound logic, the Saturn samples and a mixer (D-SND-6). SDL-free.
file(GLOB VRX_SOUND_FILES ${CMAKE_SOURCE_DIR}/assets/sounds/saturn/*.pcm)
add_library(vrx_sound
  engine/audio/vrx_sound.c
  engine/audio/vrx_sound_bank.c
  engine/audio/vrx_sound_data.c
  engine/audio/vrx_sound_mix.c
)
target_compile_options(vrx_sound PRIVATE -Wall -Wextra -Werror)
target_link_libraries(vrx_sound PUBLIC vrx_render vrx_core)
set_source_files_properties(engine/audio/vrx_sound_data.c PROPERTIES
  COMPILE_DEFINITIONS VRX_SOUND_DIR="${CMAKE_SOURCE_DIR}/assets/sounds/saturn"
  OBJECT_DEPENDS "${VRX_SOUND_FILES}")

# Minimal PC executable (S2e-a scope + S3a render hook).
add_executable(vrx
  platforms/pc/main.c
)
target_compile_options(vrx PRIVATE -Wall -Wextra -Werror)
target_link_libraries(vrx PRIVATE vrx_sound vrx_render vrx_core)

if(WIN32)
  # SDL2 present glue (D-S3-2, D-S3-7): window + scaled blit of the
  # fixed 640x480 internal framebuffer. FetchContent pinned to a
  # release tag - NOTE: the FIRST configure needs network access to
  # fetch SDL2 (cached under build/_deps afterwards).
  include(FetchContent)
  FetchContent_Declare(sdl2
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-2.32.10
    GIT_SHALLOW TRUE
  )
  set(SDL_TEST OFF CACHE BOOL "" FORCE)
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(sdl2)
  target_sources(vrx PRIVATE platforms/pc/pc_render.c platforms/pc/pc_sound.c
                             platforms/pc/pc_song.c platforms/pc/pc_career.c
                             platforms/pc/pc_records.c
                             platforms/pc/pc_options.c
                             platforms/pc/pc_ghost.c
                             platforms/pc/pc_split.c
                             platforms/pc/pc_show.c)
  target_link_libraries(vrx PRIVATE SDL2::SDL2 ole32)
  # The race songs beside the game, where it looks for them (D-CRR-12).
  add_custom_command(TARGET vrx POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:vrx>/music
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${CMAKE_SOURCE_DIR}/assets/music/cliff-road-charge.mp3
      ${CMAKE_SOURCE_DIR}/assets/music/midnight-headland.mp3
      ${CMAKE_SOURCE_DIR}/assets/music/CREDITS.txt
      $<TARGET_FILE_DIR:vrx>/music)
  # They as audio tracks for the Saturn disc; tools/saturn_build.sh runs it.
  add_executable(vrx_song_tracks tools/song_tracks.c platforms/pc/pc_song.c)
  target_include_directories(vrx_song_tracks PRIVATE platforms/pc)
  target_compile_options(vrx_song_tracks PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(vrx_song_tracks PRIVATE ole32)
endif()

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
  tests/test_render.c
  tests/test_track.c
  tests/test_collision.c
  tests/test_lap.c
  tests/test_hud.c
  tests/test_debug.c
  tests/test_determinism.c
  tests/test_quads.c
  tests/test_race.c
  tests/test_ground.c
  tests/test_menu.c
  tests/test_sidewinder.c
  tests/test_asphalt.c
  tests/test_big_dukes.c
  tests/test_sound.c
  tests/test_tune.c
  tests/test_career.c
  tests/test_records.c
  tests/test_replay.c
  tests/test_reversed.c
  tests/test_ghost.c
  tests/test_two.c
  tests/test_night.c
  tests/test_weather.c
  tests/test_shadow.c
  tests/test_show.c
  tests/fp_ref.c
)
target_compile_options(vrx_tests PRIVATE -Wall -Wextra -Werror)
target_link_libraries(vrx_tests PRIVATE vrx_sound vrx_render vrx_core)

# Handling probe (buggy-0, D-BUG-1): one lap with the test driver,
# landing / bounce / bump-stop numbers. SDL-free, not a ctest.
add_executable(vrx_handling_probe tools/handling_probe.c)
target_compile_options(vrx_handling_probe PRIVATE -Wall -Wextra -Werror)
target_link_libraries(vrx_handling_probe PRIVATE vrx_core vrx_render)

enable_testing()
add_test(NAME vrx_tests COMMAND vrx_tests)
