# Orion GB - build with GBDK-2020
# Set GBDK_HOME to your GBDK-2020 install (e.g. export GBDK_HOME=$HOME/gbdk/)
GBDK_HOME ?= $(HOME)/gbdk/
LCC = $(GBDK_HOME)/bin/lcc

# Non-banked sources live in ROM bank 0 (main, gfx, save, data).
# Everything else has "#pragma bank 255" and is placed automatically (-autobank).
SRCS = main.c gfx.c save.c data.c music.c \
       game.c econ.c ai.c tech.c map.c art.c \
       scr_title.c scr_race.c scr_galaxy.c scr_planet.c scr_build.c scr_fleet.c \
       scr_diplo.c scr_options.c scr_tech.c scr_order.c scr_colonies.c scr_encounter.c scr_end.c scr_mods.c scr_map.c scr_setup.c scr_council.c scr_trade.c scr_battle.c scr_intro.c scr_ending.c scr_design.c scr_starmap.c saturn_spin.c planet_spin.c playtime.c civ.c link.c scr_link.c logo.c dpad.c ships.c demo.c
OBJS = $(SRCS:%.c=obj/%.o)
HDRS = game.h gfx.h art.h music.h tiles_data.h art_data.h portrait_data.h mood_data.h music_data.h intro_data.h ending_data.h demo_data.h saturn_spin_data.h planet_spin_data.h

# CGB=1 (default): Game Boy Color only (-Wm-yC): double-speed CPU, GBC-only features. CGB=0: compatible build
#                  (-Wm-yc: color on a Game Boy Color, grayscale on the original Game Boy).
CGB ?= 1
ifeq ($(CGB),1)
CGBFLAG = -Wm-yC -Wf-DGBC_BUILD
else
CGBFLAG = -Wm-yc
endif
# -Wl-yt0x1B  cartridge: MBC5 + RAM + battery (banking + save games)
# -Wm-yo16     size the ROM automatically
# -Wm-ya1     1 RAM bank (8 KB save RAM)
# -autobank   pack "#pragma bank 255" files into free banks
FLAGS = -Wl-yt0x1B $(CGBFLAG) -Wl-j -Wm-yo16 -Wm-ya1 -autobank -Wb-ext=.rel -Wm-yn"ORION GB"

all: orion.gb

obj/%.o: %.c $(HDRS)
	@mkdir -p obj
	$(LCC) $(FLAGS) -c -o $@ $<

orion.gb: $(OBJS)
	$(LCC) $(FLAGS) -o $@ $(OBJS)

# Regenerate tiles_data.h from the ASCII art in tools/gen_tiles.py (needs Python 3)
tiles:
	python3 tools/gen_tiles.py > /dev/null

clean:
	rm -rf obj orion.gb *.map *.sym *.noi *.ihx *.lst

.PHONY: all clean tiles
