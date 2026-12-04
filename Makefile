# GBDK-2020 Makefile for River Raid GB
#
#   make                build river_raid.gb with the default "original" graphics
#   make THEME=cute     build river_raid_cute.gb with the alternative "cute" graphics
#   make test           host-side regression tests (gcc / clang, no GBDK needed)
#   make assets         regenerate src/assets/... from art/... (python3)
#   make check          version consistency + generated assets up to date (python3)
#   make clean          remove build outputs
#
# Graphics themes are the directories art/<theme>/ (see README "Graphics themes").

GBDK_HOME ?= /opt/gbdk
LCC = $(GBDK_HOME)/bin/lcc
HOSTCC ?= gcc
PYTHON ?= python3

THEMES = original cute
THEME ?= original
ifeq ($(filter $(THEME),$(THEMES)),)
$(error Unknown THEME '$(THEME)'. Available themes: $(THEMES))
endif

ifeq ($(THEME),original)
PROJECT ?= river_raid.gb
else
PROJECT ?= river_raid_$(THEME).gb
endif

THEME_DIR = src/assets/$(THEME)

# -Wa-l      assembler listings       -Wl-m / -Wl-j  .map and .noi symbol files
# -Wm-yc     CGB compatible header (still runs on DMG, colour on GBC)
# -Wm-yn...  cartridge title
# -I...      theme.h (CGB palettes) of the selected graphics theme
CFLAGS = -Wa-l -Wl-m -Wl-j -Wm-yc -Wm-ynRIVERRAID -I$(THEME_DIR)

SRCS = \
	src/main.c \
	src/river_gen.c \
	src/river_map.c \
	src/game_logic.c \
	src/sound.c \
	src/assets/hud_tiles.c \
	$(THEME_DIR)/bg_tiles.c \
	$(THEME_DIR)/sprite_tiles.c

HDRS = $(wildcard src/*.h src/assets/*.h) $(THEME_DIR)/theme.h

HOST_STRICT = -std=c89 -pedantic -Wall -Wextra -Werror

.PHONY: all test assets check clean

all: $(PROJECT)

$(PROJECT): $(SRCS) $(HDRS)
	$(LCC) $(CFLAGS) -o $(PROJECT) $(SRCS)

assets:
	$(PYTHON) tools/gen_assets.py

check:
	$(PYTHON) tools/check_version.py
	$(PYTHON) tools/gen_assets.py --check

test: test/test_runner
	./test/test_runner
	@for t in $(THEMES); do \
		$(HOSTCC) $(HOST_STRICT) -Wno-main -fsyntax-only -Isrc -Itest -Isrc/assets/$$t \
			src/main.c src/sound.c src/assets/hud_tiles.c src/assets/$$t/bg_tiles.c src/assets/$$t/sprite_tiles.c \
			|| exit 1; \
		echo "main.c / sound.c / assets ($$t theme): strict C89 syntax check OK"; \
	done

test/river_gen_ref.o: test/reference/river_gen_ref.c src/river_gen.h
	$(HOSTCC) -std=c99 -O2 -Isrc -c $< -o $@ \
		-Driver_gen_init_new_game=ref_init_new_game \
		-Driver_gen_restart_section=ref_restart_section \
		-Driver_gen_on_player_crash=ref_on_player_crash \
		-Driver_gen_next_block=ref_next_block \
		-Driver_row_width=ref_row_width

test/river_map_ref.o: test/reference/river_map_ref.c src/river_map.h src/river_gen.h
	$(HOSTCC) -std=c99 -O2 -Isrc -c $< -o $@ \
		-Driver_build_tile_row=ref_build_tile_row \
		-Driver_row_width=ref_row_width

test/test_runner: test/test_runner.c test/river_gen_ref.o test/river_map_ref.o $(HDRS) src/river_gen.c src/river_map.c src/game_logic.c
	$(HOSTCC) $(HOST_STRICT) -O2 -Isrc -Itest test/test_runner.c test/river_gen_ref.o test/river_map_ref.o -o $@

clean:
	rm -f river_raid*.gb *.o *.lst *.map *.sym *.noi *.ihx *.cdb *.adb
	rm -f src/*.o src/*.lst src/*.asm src/*.sym
	rm -f src/assets/*.o src/assets/*.lst src/assets/*.asm src/assets/*.sym
	rm -f src/assets/*/*.o src/assets/*/*.lst src/assets/*/*.asm src/assets/*/*.sym
	rm -f test/test_runner test/*.o
