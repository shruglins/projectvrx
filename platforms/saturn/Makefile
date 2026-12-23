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
	engine/core/vrx_options.c \
	engine/core/vrx_determinism.c \
	engine/math/fx32.c \
	engine/math/fx_trig.c \
	engine/math/fx_vec3.c \
	engine/math/fx_mat3.c \
	engine/physics/vrx_car_params.c \
	engine/physics/vrx_car_tune.c \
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
	engine/world/track_maple_valley.c \
	engine/world/track_trial_mountain.c \
	engine/world/track_big_dukes.c \
	engine/world/vrx_circuits.c \
	engine/world/vrx_weather.c \
	engine/world/props_maple_valley.c \
	engine/world/props_test_circuit.c \
	engine/world/props_trial_mountain.c \
	engine/world/vrx_props.c \
	engine/world/vrx_lap.c \
	engine/ai/vrx_line.c \
	engine/ai/vrx_opponent.c \
	engine/ai/vrx_race.c \
	engine/ai/vrx_replay.c \
	engine/graphics/vrx_font.c \
	engine/graphics/vrx_hud_values.c \
	engine/graphics/vrx_palette.c \
	engine/graphics/vrx_night.c \
	engine/graphics/vrx_rain.c \
	engine/graphics/vrx_quads.c \
	engine/graphics/vrx_road_quads.c \
	engine/graphics/vrx_road_marks.c \
	engine/graphics/vrx_object_quads.c \
	engine/graphics/vrx_prop_quads.c \
	engine/graphics/vrx_car_models.c \
	engine/graphics/vrx_scene.c \
	engine/graphics/vrx_camera_fx.c \
	engine/graphics/vrx_camera_mode.c \
	engine/graphics/vrx_camera_top_fx.c \
	engine/graphics/vrx_tv_camera.c \
	engine/graphics/vrx_overview_fx.c \
	engine/graphics/vrx_menu.c \
	engine/graphics/vrx_menu_career.c \
	engine/graphics/vrx_menu_records.c \
	engine/graphics/vrx_menu_two.c \
	engine/graphics/vrx_pause.c \
	engine/graphics/vrx_hud_panel.c \
	engine/graphics/vrx_hud_digits.c \
	engine/career/vrx_career.c \
	engine/career/vrx_records.c \
	engine/audio/vrx_sound.c \
	engine/audio/vrx_sound_bank.c

SH_SRCS := \
	main.c \
	sat_cd.c \
	sat_check.c \
	sat_game.c \
	sat_host.c \
	sat_hud.c \
	sat_lwram.c \
	sat_menu.c \
	sat_rain.c \
	sat_save.c \
	sat_sky.c \
	sat_slave.c \
	sat_sound.c \
	sat_video.c \
	$(addprefix $(ROOT)/,$(ENGINE_SRCS))

# Track cap: 64 control points = 1024 segments (D-S4-9).
SH_CFLAGS += -O2 -Werror -I. -I$(ROOT)/engine \
	-ffunction-sections -fdata-sections \
	-DVRX_TRACK_MAX_CONTROL_POINTS=64 \
	-DVRX_FX32_DIV_HEADER='"sat_div.h"' \
	-DVRX_SLOW_RAM_HEADER='"sat_lwram.h"'

# Low work RAM, and the same past the cache (sat_lwram.h).
SH_LDFLAGS += -Wl,--section-start=sat_lwram=0x00200000 \
	-Wl,--section-start=sat_lwram_uncached=0x20280000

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

# The samples: a file on the disc, not part of the program (D-SND-9). The
# list and order are those of vrx_sound_files.h, like on the PC. The size is
# checked before the file goes to the disc's directory.
SOUND_DIR := $(ROOT)/assets/sounds/saturn
SOUND_BIN := $(IMAGE_DIRECTORY)/SOUND.BIN
SOUND_OBJ := $(SH_BUILD_DIR)/sound_bin.o
SOUND_H   := $(ROOT)/engine/audio/vrx_sound_bank.h

$(SH_OUTPUT_PATH)/$(SH_PROGRAM).iso: $(SOUND_BIN)

$(SOUND_BIN): $(ROOT)/engine/audio/vrx_sound_data.c \
		$(ROOT)/engine/audio/vrx_sound_files.h $(SOUND_H) \
		$(wildcard $(SOUND_DIR)/*.pcm)
	@printf -- "$(@F)\n"
	$(ECHO)mkdir -p $(@D) $(SH_BUILD_DIR)
	$(ECHO)$(SH_CC) -fno-lto -I$(ROOT)/engine \
		-DVRX_SOUND_DIR='"$(SOUND_DIR)"' -c -o $(SOUND_OBJ) $<
	$(ECHO)$(SH_OBJCOPY) -O binary -j .data $(SOUND_OBJ) $(SOUND_OBJ).bin
	$(ECHO)want=$$(sed -n 's/^#define VRX_SOUND_BANK_BYTES \([0-9]*\)u.*/\1/p' $(SOUND_H)); \
	got=$$(stat -c %s $(SOUND_OBJ).bin); \
	if [ "$$want" != "$$got" ]; then \
		echo "SOUND.BIN: $$got bytes, vrx_sound_bank.h says $$want"; exit 1; \
	fi
	$(ECHO)cp $(SOUND_OBJ).bin $@

# The sky picture, a file on the disc too (D-SKY-1). Made by tools/gen_sky.py.
SKY_SRC := $(ROOT)/assets/sky/saturn/sky.bin
SKY_BIN := $(IMAGE_DIRECTORY)/SKY.BIN

$(SH_OUTPUT_PATH)/$(SH_PROGRAM).iso: $(SKY_BIN)

$(SKY_BIN): $(SKY_SRC)
	@printf -- "$(@F)\n"
	$(ECHO)mkdir -p $(@D)
	$(ECHO)cp $< $@
