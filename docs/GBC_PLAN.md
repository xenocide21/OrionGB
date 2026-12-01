# Orion GB - Game Boy Color edition plan

Goal: use Game Boy Color hardware to improve speed, memory and graphics. Game mechanics stay exactly as they are.

## Phase 1 - done in v1.2 GBC (dev7)
- Header is Game Boy Color only (`make` default `CGB=1`, flag `-Wm-yC`). `make CGB=0` still builds the old compatible ROM.
- Double-speed CPU: `cpu_fast()` at startup when `_cpu == CGB_TYPE`. Expected: end-turn processing roughly halves (late game 9-10 s -> about 5 s). NOT YET MEASURED: the only emulator I had on hand is DMG-only, so the double-speed path is untested. Measure in mGBA / on hardware with the on-screen PROCESSING bar and report the times.
- Everything else is unchanged; the DMG-only emulator regression runs (turn times, stack depth 322-338 bytes) are identical to dev6.

## Phase 2 - RAM (32 KB instead of 8 KB)
Facts: WRAM is C000-CFFF (fixed) + D000-DFFF (switchable, 7 banks). Our static data is 6011 bytes (spans C0A0-D82F) and the stack is at DFFF, both inside the area that bank switching would hide. GBDK-2020 documents WRAM banking as unsupported ("the stack must be moved").
Plan: do NOT switch the bank the stack and data live in. Keep banks 2-7 (24 KB) as bulk storage reached only through a small hand-written routine in bank 0 that disables interrupts, switches SVBK, copies with registers only (no stack use), switches back and re-enables interrupts: `wram_get(bank, off, dst, len)` / `wram_put(...)`.
Uses: bigger galaxies (64-96 systems) and larger AI state, replay/scratch buffers for battles, cached screen tilemaps so screens redraw instantly, decompression buffers for bigger illustrations.
Cost: copy time (small) and a size change of the save format (bump the save magic).

## Phase 3 - graphics (VRAM bank 1, 768 tiles, 8+8 palettes)
Current limits: 384 tiles, shared between font and art, so screens reuse tiles heavily.
Per screen, in order of impact:
1. Galaxy map: ownership colors per tile (palette per race), star sizes, fleet icons colored by owner, moving-ship trails, scanner range overlay.
2. Planet screen: larger animated planet art per type (6 types), colored ratio bars, icon per module.
3. Battle scenes: unique sprites per hull, shield/armor hit effects, muzzle flashes and explosions with palette flashes.
4. Design screen: module icons, slot-type icons (weapon, engine, power, armor, accessory), stat bars.
5. Diplomacy/encounter portraits: richer 4-color-per-tile portraits with expression variants (mood).
6. Fleet/orders/tech/colonies: icons, tier badges, category colors, consistent palettes per screen.
7. Title/ending/intro: full-color Saturn, parallax stars, color fades.
Rules: DMG fallback is dropped from new art (`CGB=0` build keeps old art); palettes are defined once in a table so each race has a theme color.
Decisions needed from the maker: art direction (palette per race, UI chrome color, font treatment), and whether to keep the compatible build as a second download.

## Phase 4 - cleanup
Remove the `is_cgb` branches (gfx.c, scr_intro.c, scr_ending.c) from the default build to free ROM and simplify code; keep the CGB=0 build only if a compatible download is still wanted.
