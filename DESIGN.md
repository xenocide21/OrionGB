# Orion GB: Design Doc (v1.0)

Unofficial, non-commercial fan project. Not affiliated with or endorsed by the rights holders of Master of Orion.

## Goal
A turn-based 4X for Game Boy Color: explore, expand, exploit, exterminate, boiled down to a 20-30 minute game.

## Platform
- Game Boy Color (SM83 CPU), C + GBDK-2020. Runs on original Game Boy in grayscale.
- Cartridge: MBC5 + RAM + battery, ROM size chosen automatically (-autobank), 8KB SRAM for saves.
- Banking: bank 0 holds main.c, gfx.c, save.c, data.c (shared tables, the `g` and `opt` globals). Everything else is `#pragma bank 255` and called as BANKED. Never pass a pointer to banked const data across banks; shared tables live in data.c.
- Screen: 160x144, 20x18 tiles. Everything is menus + one scrolling map.

## Screens (v1.0)
| Screen | File | What it does |
|---|---|---|
| Title | scr_title.c | NEW GAME / CONTINUE / OPTIONS, Saturn in the background |
| Race select | scr_race.c | Pick Terrans, Cogwright, Sskar or Ursari |
| Map select | scr_map.c | Lattice / Spiral / Random with a star preview |
| Galaxy setup | scr_setup.c | Rivals 1-3, ultra-rich likelihood, victory (conquest / diplomacy / either) |
| Council | scr_council.c | Supreme Leader vote every 20 turns |
| Trade | scr_trade.c | Negotiate: your credits/techs for one of theirs |
| Galaxy map | scr_galaxy.c | 24 systems on a 20x28 world, 10x14 scrolling viewport, fog of war, info panel, pop-up menu; also the target picker for fleet orders |
| Planet | scr_planet.c | Planet illustration, pop/growth/prod/econ/bases, current production item with progress + ETA, fleet at the system |
| Production | scr_build.c | Pick what the planet builds (10 items) |
| Technology | scr_tech.c | 3 trees x 5 levels, pick the research focus |
| Fleets | scr_fleet.c | List of your fleets with composition, destination and ETA; A opens orders |
| Fleet orders | scr_order.c | Choose how many of each ship type to send, then pick a target; colonize; load/unload population |
| Diplomacy | scr_diplo.c | Relations with the 3 other empires: offer peace / declare war |
| Colonies | scr_colonies.c | List of your colonies (pop, what each builds) plus finances: tax, planet income, fleet upkeep, net per turn, bank; A opens a planet |
| Encounter | scr_encounter.c | First contact, demands, tech gifts, peace offers and war declarations with a race portrait, mood bar and the race's own music |
| End | scr_end.c | Victory / defeat screen (erases the save) |
| Options | scr_options.c | Music, difficulty (placeholder), autosave, erase save |

Screens are `enter()` + `update()` pairs dispatched by a switch in main.c. To add one: add an id to the enum in game.h, write the two functions, add a case in both switches in main.c and the file in the Makefile.

## Controls
- Galaxy map: D-Pad jumps to the nearest system in that direction (the view scrolls), A = planet screen (scouted systems only), B = menu, START = end turn
- Menu pop-up: FLEETS, COLONIES, TECH, DIPLOMACY, END TURN, SAVE GAME, QUIT
- Fleet orders also has INVADE PLANET (transports with troops at an undefended enemy planet)
- Planet: A = production list. Production list: A = select, B = back
- Fleet list: A = orders. Orders: Up/Down pick a row, Left/Right change how many ships, A on a ship row = choose target on the map, A on COLONIZE/LOAD/UNLOAD = do it
- Target mode (galaxy map): pick a system, A = send (the panel shows the ETA), B = cancel

## Economy
- Production (PP) per turn = pop x (race multiplier + planet economy level + ECONOMY tech) / 10.
- Population grows logistically: slow when tiny, fastest around half full, slow near the cap. Economy level and ECONOMY tech speed it up. Economy is bought with PP (cost rises per level).
- A planet builds one item at a time: a ship (FIGHTER, DESTROYER, CRUISER, SCOUT, COLONIZER, TRANSPORT), ECONOMY, DEF BASE, CREDITS, or RESEARCH. Changing the item resets progress.
- Credits: tax of pop/20 per planet per turn, plus CREDITS planets turn PP into credits (10 PP = 1). Each finished ship costs a credit fee (cost/75). Fleet upkeep is total fleet cost/600 per turn, so a fleet cannot grow without limit.
- Research: RESEARCH planets generate research points into the focus tree. Level cost = 400 + 300 x level (tenths of RP). Sskar research at 70%.

## Technology
| Tree | Levels | Effect |
|---|---|---|
| ECONOMY | Fusion Power, Hydroponics, Robotics, Terraforming, Nanofactory | +production and growth |
| SHIPS | Destroyers, Cruisers, Ion Drives, Laser Arrays, Armor Plating | L1 unlocks destroyers, L2 cruisers, L3+ ship speed; also scales ship damage |
| DEFENSE | Point Defense, Deflectors, Autocannons, Shield Grid, Fortress | reduces damage taken |

## Ships and combat
| Ship | Cost (PP) | ATK | HP | Speed | Notes |
|---|---|---|---|---|---|
| Fighter | 15.0 | 3 | 4 | 5 | beats cruisers |
| Destroyer | 30.0 | 5 | 8 | 4 | beats fighters, needs SHIPS 1 |
| Cruiser | 60.0 | 9 | 16 | 3 | beats destroyers, needs SHIPS 2 |
| Scout | 8.0 | 0 | 2 | 7 | reveals systems within 4 tiles on arrival |
| Colonizer | 50.0 | 0 | 6 | 3 | founds a colony on a free system (consumed) |
| Transport | 25.0 | 0 | 6 | 3 | carries 1.0 pop each |

- Triangle: FIGHTER > CRUISER > DESTROYER > FIGHTER. Damage is x1.5 against the type you beat, x0.5 against the type that beats you, x1 otherwise.
- Each side is one pool of hit points; three rounds per turn; damage is spread over the whole stack, so big stacks survive longer. Defense bases act as stationary guns (ATK 5, HP 12).
- Battles only happen with empires you are at war with, at systems where both sides have ships (or a planet with bases). Combat continues each turn until one side is gone.
- Fleet travel: distance (octagonal tiles) / slowest ship speed, rounded up. A fleet can be split: only the ships you choose leave.
- Invasion: troops = cargo (x1.5 Ursari) vs defenders = pop/2 (x1.5 Ursari); needs war, no bases, no enemy warships present.

## Map and colors
- 20x28 tile world, 24 real-named star systems (generated by tools/gen_world.py), 10x14 viewport that scrolls when the cursor nears the edge (the screen redraws with the LCD off for one frame).
- Fog of war: systems start as `?` until a fleet or colony sees them. Your home reveals a radius of 5 tiles.
- Star colors: green = yours, blue = friendly, gray = neutral/unowned, red = enemy (at war). Gold arrows on the rules show which way the map scrolls.

## Races
| Race | Name | Growth | Production | Notes |
|---|---|---|---|---|
| Humans | Terrans | 6 | x1.0 | balanced, trade/diplomacy bonus (not yet implemented) |
| Robots | Cogwright Collective | 4 | x1.4 | high production, slow growth |
| Lizards | Sskar | 9 | x0.9 | fast breeders, weak research |
| Bears | Ursari | 5 | x1.0 | strong troops, cheap defense (not yet implemented) |

All numbers are placeholders (see constants at the top of game.c and the tables in data.c). A native simulator (outside the repo) was used for the first balancing pass.

## Diplomacy rules (placeholder)
- Peace is accepted if the other empire's attitude is 40 or higher. Declaring war drops attitude by 30.

## AI (ai.c)
- Each AI has its own fog of war, scouts, colonizes, builds fleets, researches and invades. Per turn: fleets, muster, war, recall, production, focus.
- AIs are at peace with each other; only relations with the player matter. Temperament baselines in `ai_base` (Sskar are aggressive).
- Difficulty scales AI production (0.8/1.0/1.2) and the attack threshold.
- Encounters (`enc_update`): contact -> HELLO; attitude >=65 TECH gift; >=55 PEACE offer; <30 DEMAND (pay credits); <20 WAR. 24-43 turn cooldown per race.

## Music (music.c, tools/gen_music.py)
- 4 channels (pulse x2, wave bass, noise), driven by a VBlank ISR. Track 0 = overworld (all screens), tracks 1-4 = one per race (race select and encounters). Generated into music_data.h.

## Save data
- Game block at 0xA000: magic "OGB4" + checksum + the `Game` struct (643 bytes). Change the struct = bump the magic.
- Options block at 0xA800: magic "OPT1" + checksum.
- Autosave on end turn (option), manual save from the menu.

## Memory / graphics
- BG tiles: 0-95 font, 96-118 UI tiles (tools/gen_tiles.py), 128+ screen-specific art: title logo (6 letters x 4 tiles, runtime-built), Saturn (9x8 tiles after the logo), planet illustrations (4x4 tiles).
- Planet and Saturn art is generated by tools/gen_art.py (procedural shading, 6 biomes) into art_data.h. Their colors replace one BG palette slot per screen (pal_load); screen_reset restores the defaults.
- 8 CGB palettes in gfx.c. Text color comes from the palette, so one font serves every color.
- Window layer is used for pop-up menus.

## Milestones
1. [done] Vertical slice: star map, selection, end turn
2. [done] Title, save/load, options, race select, screens, info panel, placeholder economy
3. [done] v0.3: economy/credits, production choice, tech, ship types, fleet orders + movement, scouting/fog, colonizing, transports, rock-paper-scissors combat, scrolling 24-system map, planet illustrations, Saturn title
4. [done] v0.4: AI opponents, encounters, colonies screen, music, race portraits, invasion
5. [done] v0.5: ratio-bar economy, 64-tech tree, planet modules, relocation, moving-ship markers
6. [done] v0.6: persistent damage + yard repair, maps, galaxy setup, council vote, trade negotiation
7. [done] v0.7: fleet upkeep + desertion, cruiser bombardment, lock fix, council theme, soundtrack export
8. [done] v0.8: live battle scenes + SFX, orbiting foreign fleets, end-turn speedup
9. Polish (ongoing)
10. Balance and playtest

## Open questions
- How should planets be captured (troop transports vs. bombardment)?
- Should fleets be visible on the map while travelling?


## v0.5 economy and tech
- Each planet splits its production over five bars (SHIP / DEF / IND / ECO / TECH, 5% steps, lockable). ECO is raised automatically to the minimum that keeps the planet clean.
- Bar output that cannot be used (factories maxed, bases maxed, no shipyard) goes to the planet RESERVE, which funds modules and speeds ships.
- Production = population x factories, scaled by mineral wealth and tech. Waste from factories lowers growth until cleaned (ECO).
- Starving planets are fed from surplus planets automatically; Clean planets feed themselves.
- Tech: 4 categories (Construction, Planetology, Starships, Computers) x 8 tiers x 2 options. One tech is researched at a time with all empire RP; you pick A or B each tier, the other must be traded for (diplomacy START) or gifted.
- Modules (14): shipyard, biodome, hydroponics, atmosphere generator, soil enrichment, bank, stock market, diplomacy center, robo factory, recycler, scanner, lab, shield, clone center. Unlocked by tech, each has per-turn upkeep paid in credits (broke = non-economic modules switch off).
- Relocate (production screen, START): new ships fly to another of your systems. In-flight fleets show as blinking markers on the galaxy map.
- Save format OGB5 (old saves incompatible). ROM 128 KB, MBC5.


## v0.6
- Damage persists: each fleet carries a wound (HP lost). Idle damaged fleets at an owned planet with a shipyard are repaired at the next turn change. Bases heal for free after combat.
- Maps: LATTICE (original hand-placed), SPIRAL (two arms), RANDOM (seeded scatter). 24 systems always; map_build() regenerates them from (map, seed), also after loading.
- New game flow: race > map > setup (rivals, richness, victory).
- Council: every 20 turns unless victory is CONQUEST. An AI votes for you if at peace with attitude >= 70 (>= 55 when you are far bigger); non-aggressive AIs may back a much stronger AI; others vote for themselves. Unanimous among living races wins; you may vote for another to play on.
- Trade: a tech is worth 40 + 30*tier. A race asks (160 - attitude)% of that. Offers under half the ask are insults (attitude -5). AIs sometimes offer to buy one of your techs with a tech or credits.
- Save format OGB6 (old saves incompatible).

## v0.7
- Upkeep: each planet supports 700 PP of ships free (SUPPLY_PER_PLANET); beyond that upkeep is x3. If credits cannot cover upkeep, 10% of each warship type deserts every turn. Applies to AIs too; this breaks the late-game stacks of 99 ships.
- Bombardment: a race holding 8 Starships techs (BOMBARD_TECHS) has cruisers that destroy 1 enemy base per cruiser per turn while sitting over an enemy planet at war.
- Locked ratio bars are never touched, including by the forced ECO clean-up.
- Council theme (track 5, TRK_COUNCIL). tools/render_ost.py renders all tracks to WAV through a model of the GB sound chip.
- Options row SFX removed; setup row ULTRA RICH renamed MINERALS.
- Bot results (native sim): diplomacy wins on every difficulty; conquest wins on most Easy/Normal/Hard runs once upkeep is in.

## v0.8
- Battle scenes (scr_battle.c): every fight in an end turn is recorded into battles[] (a before/after snapshot per side, 3 rounds). After the turn, SCR_BATTLE replays each one: planet, both forces as icons, HP bars, base turrets, lasers and explosions with SFX. A skips to the result, then the next battle; START ends all.
- SFX: laser, boom, hit, round, win, lose (music.c; the music ducks while a battle plays). Options has a SOUND FX toggle.
- Foreign fleets are never drawn as docked: on the planet screen they circle the planet (planet_update), tinted by relation, whenever you own the planet or have ships there.
- Speed: 32-bit divides replaced by udiv() (16-bit when the value fits) in econ.c; end turn went from ~2.3 s to ~1.6 s in the emulator.

## v0.9
- End screen: war record (ships killed/lost, troops killed/lost, planets taken/lost) in Game.stats; save magic OGB7.
- Victory fanfare (track 6) and defeat elegy (track 7), one-shot tracks (music.c `once`); added to the OST.

## v0.8.1
- Fix: leaving the battle scene left base turret sprites (OAM 27-30) on screen; screen_reset now hides OAM 0..39.

## v1.0
- Galaxy size: SMALL 16 / MEDIUM 24 / LARGE 32 / HUGE 48 systems, picked on the map screen (LEFT/RIGHT). g.nsys (saved) is the live count; NUM_SYSTEMS is now `g.nsys`, MAX_SYSTEMS (48) sizes the arrays. World size grows with the galaxy (16x24, 20x28, 24x32, 28x40 tiles, ~23 tiles per star) via world_w/world_h set in map_build().
- Generators scale: lattice = bands of four (the original hand-made table at 24; other sizes reuse its rows), spiral = two arms of n/2, random unchanged. Lattice homes are the four corners.
- 24 extra star names; the full list is shuffled for spiral/random and SOL is always the player's start.
- explored[] is 6 bytes (48 systems); MAX_FLEETS 32. Game struct 2335 bytes (SRAM slot is 4 KB). Save magic OGB8.
- Native bot: all sizes win on diplomacy; conquest wins at medium/large, times out at small/huge under the bot's turn cap.

## v1.01
- Text audit: every on-screen string checked against its column and width. Fixed clipped lines on the diplomacy (FIND THEM WITH SCOUTS), tech (option names, effects, known list), production, council, end, trade and colonies screens; module descriptions; battle result messages (WON AT / LOST AT).
- footer() starts at column 0 for 20-character messages. Effect labels shortened (FACT OUTPUT, PRODUCTION, MAX POP...) so "+NN% label" fits; unlock effects read "NEW <module>".

## v1.02
- Header: from turn 1000 the turn counter shows as "T1234" instead of "TURN 1234", so long screen titles (TECHNOLOGY, KNOWN TECH) never collide with it.

## v1.1 - six races, rivals with opinions
- Two new races: **Panthari** (cats; best gunners, +25% attack, strike first in the opening round) and **Corvari** (birds; fast, +1 speed, +20 defence in battle, but planet shields only give 15 instead of 30). Portraits by gen_portraits.py, themes by gen_music.py (tracks 5 and 6; council/fanfare/dirge moved to 7/8/9).
- Race select shows six rows. You face a seeded draw of 1-5 rivals out of the other five (max 3 on Small, 4 on Medium, 5 on Large/Huge), so you never know who is out there until you find them. `g.inplay` holds the mask.
- AI-vs-AI relations: `g.arel[a][b]` (0xFF = never met) and `g.aatt[a][b]` (shared attitude). `ai_diplo()` runs every 3rd turn: a pair that has seen each other starts at the average of their temperaments plus a grudge (cats vs birds -25, Sskar vs Ursari -18, Sskar vs anyone -5, Terran/Cogwright +10, Terran or Cogwright vs others +5). It drifts there with random weather. Below 20 = war (the pair must be otherwise at peace), 30 and up ends a war (war weariness adds 15 to the target), 50 = peace, 62 = alliance, <50 breaks it. Peaceful pairs drift up a bit.
- Allies join wars: if A is at war with B, an ally C of A who is not fond of B (attitude < 40; 1 in 3 per check) declares war on B, unless B already fights two. If B is the player, C declares war (or, when its mood is above 45, loses 3 attitude every 9 turns).
- Wars between AIs are real: battles (`fight()` is generic; only fights with the player are recorded for scenes and the war record), invasions, bombardment, targeting in ai.c all use `at_war(a, b)`.
- The AI's mood toward the player starts from its temperament plus half the grudge between the two races (`ai_temper`), so a Corvari AI dislikes a Panthari player.
- Diplomacy screen: up to five rows, and a line "WAR WITH x" / "ALLY OF x" for races you have both met. The turn line shows "WAR: a-b", "PEACE: a-b", "ALLIES: a-b" when you know both.
- Harder diplomacy: an AI votes for you only if it is at peace with you and its attitude is 70/75/80 (easy/normal/hard) and, on normal and hard, you are at least 2/3 (normal) or as big as it is in systems. The 2x-bigger clause needs 60/65/70. Bots (expanding): easy 24/24 win, normal about 17/24 (turns 100-440), hard 5/24.
- Speed: end-turn work cut by about 40% (AI caches its war flag and income per turn, battles skip systems where fewer than two empires are present, 32-bit divisions by 100 go through a two-step 16-bit path, planet_prod is no longer evaluated twice per planet). Large 5-rival game at turn 120: 3.2 s; 3 rivals: 2.2 s.
- Save magic is now OGB9 (Game grew: arel, aatt, inplay).

## v1.11 - intro cinematic
- New game (setup screen, A/START on "START GAME") now plays `scr_intro.c` before the galaxy map; START/A/B skips it, CONTINUE does not play it. About 28 s: deep space, approach, the planet (white-out warp), orbit with a colony pod drop, then the title card (START to begin).
- Everything is drawn in code on top of data from `tools/gen_intro.py` (run it to regenerate `intro_data.h`): planets are shaded offline (banded clouds, Bayer dither, bright limb) and stored as tiles (~4 KB); ship, flame, pod, star and streak sprites; stars are 26 sprites with three parallax layers; captions sit on the window layer so the background can scroll under them. Pitfall found: shading planets on the console is far too slow (about 2400 cycles per pixel), hence offline.
- The score (13 bars x 128 frames, about 670 bytes) is played by a per-frame player inside scr_intro.c (not the vblank engine), so it lives in the intro's own bank; the noise channel stream also carries the sound effects (whoosh, engine thrum, landing boom) and the lead carries the falling-pod zap. It honours the Music option. Time is taken from `sys_time`, so a slow frame never desyncs the music.
- Sprite tiles 64+ and BG tiles 120+ are used by the intro, sprite palettes 5-7; the game's own screens reload what they need on entry.
- Compiler note: a chained ternary choosing the shot (`t < a ? 0 : t < b ? 1 : ...`) was miscompiled by SDCC (begin_shot got the wrong argument); it is an if-chain now.

## v1.12 - surrender
- New encounter `ENC_SURRENDER`. When you are at war with a race and hold at least twice its systems plus 2, it asks to yield (checked with the normal envoy cadence: cooldown 24-43 turns, then about 1 turn in 6). ACCEPT SURRENDER: peace, the race's attitude is raised to at least 45 (so it does not declare war again at once) and it pays you `enc_demand_amount()` credits (capped by what it has). FIGHT ON: the war continues; it will ask again after the cooldown. It replaces the ordinary ceasefire offer while you are that far ahead.
- Peace otherwise still depends only on attitude (40 to accept, 50 for the AI's own ceasefire offers); fighting well does not change it.
- Bot test (EXPAND=1, 4 sizes x 6 seeds, plus 6 more seeds on hard): diplomacy bots unchanged on all three difficulties (the passive bot is never far enough ahead); conquest bot on hard, rejecting vs accepting every surrender: 18/48 vs 21/48 conquest wins, normal 13/24 vs 11/24, so no meaningful change in the win rate. Kept on for every difficulty.

## v1.12.1 - cursor fix
- The intro's stars use OAM slots 0..25, and slot 0 is also the galaxy-map cursor. `cursor_show` only moved the sprite, so after a new game's intro the cursor kept the star's tile and "behind the background" flag (a grey dot that vanished on planets). `cursor_show` now sets the cursor tile and properties every time.

## v1.12.2
Diplomacy screen: rows 10-12 are now cleared before the stats are drawn, so leftover characters from the "NO CONTACT YET" text or a previously selected race no longer show through (ATTITUDEC, SYSTEMSE2, SHIPSS. 4).
