# GBDK-2020 Makefile for River Raid GB
GBDK_HOME ?= /opt/gbdk
LCC = $(GBDK_HOME)/bin/lcc

PROJECT = river_raid.gb
CFLAGS  = -Wa-l -Wl-m -Wl-j

SRCS = \
	src/main.c \
	src/river_gen.c \
	src/river_map.c \
	src/game_logic.c \
	src/assets/bg_tiles.c \
	src/assets/hud_tiles.c \
	src/assets/sprite_tiles.c

all: $(PROJECT)

$(PROJECT): $(SRCS)
	$(LCC) $(CFLAGS) -o $(PROJECT) $(SRCS)

clean:
	rm -f $(PROJECT) *.o *.lst *.map *.sym *.noi *.ihx src/*.o src/*.lst src/*.asm src/*.sym src/assets/*.o src/assets/*.lst src/assets/*.asm src/assets/*.sym