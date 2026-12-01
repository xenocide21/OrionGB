# Orion GB

An unofficial, non-commercial fan demake of a classic space 4X for Game Boy Color.
Not affiliated with or endorsed by the rights holders of Master of Orion.

## Build
1. Install GBDK-2020 (https://github.com/gbdk-2020/gbdk-2020/releases) and point `GBDK_HOME` at it.
2. `make`  ->  produces `orion.gb`
3. Open in an emulator (mGBA, SameBoy, BGB) or flash to a cartridge.

Only needs Python 3 if you edit the art: change `tools/gen_tiles.py`, run `make tiles`, then `make`; for planets/Saturn run `python3 tools/gen_art.py`. Generated `tiles_data.h` and `art_data.h` are included.

## Files
- main.c        boot, input, screen state machine
- game.h/.c     data structures, fleets, combat
- econ.c        ratio-bar economy, modules, terraforming, end-of-turn
- tech.c        64-tech tree and module tables, trading, trade values
- ai.c          AI production, research, war and trade
- data.c        constant tables (systems, races, ships) and the global game state
- art.c/.h      planet and Saturn illustrations (data in art_data.h)
- save.c        SRAM save/load with checksums
- gfx.h/.c      palettes, font text, boxes, bars, window layer, title logo
- map.c         galaxy generators (lattice, spiral, random)
- scr_*.c       one file per screen
- tools/gen_tiles.py   ASCII-art tile editor -> tiles_data.h
- tools/gen_art.py     procedural planet + Saturn art -> art_data.h (and a preview PNG)
- tools/gen_music.py    song data -> music_data.h (6 tracks)
- tools/render_ost.py   renders the songs to audio (needs numpy + scipy; ffmpeg to encode)
- tools/gen_world.py   star positions for the 20x28 galaxy
- scr_starmap.c full-screen star map (SELECT on the galaxy screen)
- saturn_spin.c / planet_spin.c  rotating Saturn with moons, spinning planets
- playtime.c    play time counter (end statistics)
- dpad.c        free-cursor d-pad handling
- tools/gen_portraits.py  race portraits with hostile/neutral/friendly faces
- DESIGN.md     design doc and roadmap
