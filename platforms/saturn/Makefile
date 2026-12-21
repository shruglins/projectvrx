# Saturn disc (S4). Compiles the shared engine/ files in place with YAUL.
# Run through tools/saturn_build.sh (docs/saturn_build.md), not directly.

ifeq ($(strip $(YAUL_INSTALL_ROOT)),)
  $(error YAUL_INSTALL_ROOT is not set: source ~/.yaul.env first)
endif

ROOT := ../..
OUT  := $(ROOT)/build-saturn

SH_PROGRAM    := vrx
SH_BUILD_DIR  := $(OUT)/obj
SH_OUTPUT_DIR := $(OUT)
IMAGE_DIRECTORY        := $(OUT)/cd
AUDIO_TRACKS_DIRECTORY := $(OUT)/audio-tracks

# After the names above: it bakes them into the linker flags.
include $(YAUL_INSTALL_ROOT)/share/build.pre.mk

# The same engine sources as vrx_core in CMakeLists.txt, plus the shared
# fixed-point parts of engine/graphics.
ENGINE_SRCS := \
	engine/core/vrx_core.c \
	engine/core/vrx_sim.c \
	engine/core/vrx_determinism.c \
	engine/math/fx32.c \
	engine/math/fx_trig.c \
	engine/math/fx_vec3.c \
	engine/math/fx_mat3.c \
	engine/physics/vrx_car_params.c \
	engine/physics/vrx_drivetrain.c \
	engine/physics/vrx_physics.c \
	engine/physics/vrx_barrier.c \
	engine/physics/vrx_contact.c \
	engine/world/vrx_track.c \
	engine/world/vrx_track_mesh.c \
	engine/world/vrx_scenery.c \
	engine/world/vrx_raised.c \
	engine/world/track_circuit_v1.c \
	engine/world/track_offroad_8.c \
	engine/world/track_sidewinder.c \
	engine/world/vrx_circuits.c \
	engine/world/vrx_lap.c \
	engine/ai/vrx_line.c \
	engine/ai/vrx_opponent.c \
	engine/ai/vrx_race.c \
	engine/graphics/vrx_font.c \
	engine/graphics/vrx_hud_values.c \
	engine/graphics/vrx_palette.c \
	engine/graphics/vrx_quads.c \
	engine/graphics/vrx_road_quads.c \
	engine/graphics/vrx_road_marks.c \
	engine/graphics/vrx_object_quads.c \
	engine/graphics/vrx_car_models.c \
	engine/graphics/vrx_scene.c \
	engine/graphics/vrx_camera_fx.c \
	engine/graphics/vrx_camera_mode.c \
	engine/graphics/vrx_camera_top_fx.c \
	engine/graphics/vrx_overview_fx.c \
	engine/graphics/vrx_menu.c \
	engine/audio/vrx_sound.c \
	engine/audio/vrx_sound_bank.c \
	engine/audio/vrx_sound_data.c

SH_SRCS := \
	main.c \
	sat_check.c \
	sat_game.c \
	sat_host.c \
	sat_hud.c \
	sat_menu.c \
	sat_slave.c \
	sat_sound.c \
	sat_video.c \
	$(addprefix $(ROOT)/,$(ENGINE_SRCS))

# Track cap: 64 control points = 1024 segments (D-S4-9).
SH_CFLAGS += -O2 -Werror -I. -I$(ROOT)/engine \
	-ffunction-sections -fdata-sections \
	-DVRX_TRACK_MAX_CONTROL_POINTS=64 \
	-DVRX_FX32_DIV_HEADER='"sat_div.h"' \
	-DVRX_SOUND_DIR='"$(ROOT)/assets/sounds/saturn"'

# The 352x240 screen and 28.64 MHz CPUs (D-S5-34); VRX_WIDE=0 for 320x224.
VRX_WIDE ?= 1
ifeq ($(VRX_WIDE),1)
SH_CFLAGS += -DVRX_SCREEN_WIDE
endif

# Timers inside the engine (vrx_prof.h): tools/saturn_build.sh profile.
ifeq ($(VRX_PROFILE),1)
SH_CFLAGS += -DVRX_PROF_HEADER='"sat_prof.h"'
endif

IP_VERSION           := V0.400
IP_RELEASE_DATE      := 20261220
IP_AREAS             := JTUBKAEL
IP_PERIPHERALS       := J
IP_TITLE             := Project VRX
IP_MASTER_STACK_ADDR := 0x06004000
IP_SLAVE_STACK_ADDR  := 0x06001E00
IP_1ST_READ_ADDR     := 0x06004000
IP_1ST_READ_SIZE     := 0

include $(YAUL_INSTALL_ROOT)/share/build.post.iso-cue.mk
