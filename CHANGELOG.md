## 1.5.1
- NEW: SCRAP SELECTED on the fleet order screen: pick how many ships of each design with < >, choose SCRAP SELECTED and press A twice. The ships are scrapped at one of your own worlds for half their build price in credits (up to a 9999 bank).

# Orion GB changelog

## 1.5.0
- FASTER: fleet upkeep asks for each ship design once instead of once per fleet (late-game turns are a little quicker).
- CHANGED: 64 fleet slots (was 48; saves from 1.4.x convert on load). The AIs leave 10 free for you.
- NEW: the diplomacy screen shows SCORE (your rating) and SCORN (contempt) at the bottom.
- NEW: TINY galaxy size (12 stars) on the map screen (< > cycles Tiny, Small, Medium, Large, Huge). Tiny holds up to 2 rivals.
- NEW: in link play the RIVALS row can go down to 0 (a pure 1 v 1, no computer empires); a link game holds at most one rival fewer than a solo game.
- NEW: hostile worlds need Planetology before you can settle them: BARREN needs SOIL ENRICHMENT, ICE needs BIODOMES, LAVA needs ATMOS GENERATOR.
  The order screen says which tech is missing; the AIs wait for the tech too (and now research those first).
- FIXED: the "idle empire" check (civ.c) overflowed for big empires: a huge, rich player was rated as backward, built up CONTEMPT, showed as HUNTED,
  had treaties dropped and rivals declare war. The comparison now uses 32-bit maths. (Old games keep their contempt, which fades 2 per turn.)

## 1.4.3
- FIXED: the first 1.4.3 build showed a blank/red screen: the always-loaded ROM bank 0 had overflowed by ~180 bytes. The save converter now lives in a banked file (bank 0 has only a few bytes to spare, so new always-loaded code must go in banked files).
- CHANGED: the galaxy now has 48 fleet slots (was 32), shared by all empires, for huge galaxies. Each slot costs 18 bytes of RAM; about 830 bytes
  are still free for the stack. Saves from 1.4.2 and earlier are converted automatically when loaded (and the attract-mode demo too).
- Fleet slots and sprites are separate things now: the maps still show at most 32 ships in flight as markers.
- Link play: both Game Boys must run 1.4.3 (the game state that crosses the cable has grown).

## 1.4.2
- FIXED: in big late-game empires fleets could not be sent ("CAN'T GO THERE"), even between your own worlds, and newly built ships could vanish.
  The galaxy has 32 fleet slots shared by every empire; when they ran out a fleet could not be split and nothing new could appear.
  Now: fleets that are in the same place doing the same thing are merged automatically when slots run low (before a split, before a ship
  is built, and at the start of a turn), the computer empires always leave a few slots free for the players, and if the slots are still
  full the galaxy screen says "FLEETS FULL-SEND ALL" (sending the whole fleet never needs a free slot). Saves are unchanged.

## 1.4.1
- CHANGED: terraforming now climbs the whole ladder one step at a time: Lava and Ice -> Barren -> Desert -> Ocean -> Terran
  (before, Desert jumped straight to Terran and Ocean never improved). Each step still needs the ATMOS GEN module and ECO production,
  and each one makes the world a better place to live (more food). The planet's picture changes with its type, so a world visibly matures
  as it is terraformed.
- NEW: the turn report says when a world climbs a step ("<NAME> NOW DESERT").

## 1.4 dev3
- FIXED: a fleet the guest made in the same turn as one the host made (both take the lowest free slot) was dropped by the host. It now goes into the next free slot.

## 1.4 dev2
- FIXED (important): the host never applied the guest's planet changes and a compiler bug scribbled a planet record over
  memory next to the text settings, which made all text vanish on the host after the first turn. dev1 host was broken.
- Council vote counts both humans: both vote, a leader needs both humans plus every AI empire.
- Battle replays for the guest (up to 2 fights per turn).
- Link games autosave on the host (and SAVE in the menu). LINK PLAY > RESUME LINK GAME on the host, JOIN A GAME on the
  guest, carries on from the last finished turn. If the link drops the other empire goes to the AI and autosave pauses
  so the link save stays intact.

## 1.4 dev1 (Game Boy Color, link cable play - work in progress)
- LINK PLAY on the title screen: two players, one on each Game Boy (or two emulators with a network link cable).
- Both players connect, roll a d20 (ties reroll); the winner picks a race first, the other picks from the rest.
- The host sets up the galaxy and deals it; turns are simultaneous: each player plays, presses END TURN, and the
  host runs the turn and sends the result. AI rivals meet, trade with and threaten both players.
- Offers between the players: peace, trade (techs and credits) and war. An offer made this turn reaches the other
  player at the start of their next turn, and their answer comes back the turn after.
- Known gaps: the council vote only counts the host, no battle replays or saves in link games, a dropped link ends
  the link game, turns are slow (see MULTIPLAYER.md).

## 1.3 (Game Boy Color edition)
- Game Boy Color only ROM (`.gbc`) using full colour; the plain `.gb` build stays as a second download.
- Race themes: every race recolours the whole interface.
- Full-screen STAR MAP (menu or SELECT): race colours, `?` for unexplored stars, owner popup with distance to your nearest planet, fleet markers, rich-star tints. Also shown in the attract demo.
- Free cursor on the galaxy and star maps (no more snapping with diagonals).
- Title screen: rotating Saturn with orbiting moons.
- Rotating planets on planet and battle screens, colour-coded battle effects.
- Ship design screen: module icons and coloured stats.
- Race portraits change mood (hostile / neutral / friendly) on encounter and trade screens.
- Planet screen: colour-coded production split with a stacked bar.
- Consistent colours on fleet, orders, tech and colonies screens.
- End statistics show play time (hours and minutes, saved with the game).
- Civilization rating (systems and their development plus fleet power). Sit idle and fall behind the rivals and you become SCORNED, then HUNTED (treaties lapse, the strongest rival declares war), then DOOMED (rivals annex your worlds). Works on every difficulty; shown as STANDING on the diplomacy screen, and RATING with your rank on the end screen.
- Diplomacy: paid trade offers are more frequent, free technology gifts are rarer.
- Planet screen: reserve/bases row no longer cut off.
