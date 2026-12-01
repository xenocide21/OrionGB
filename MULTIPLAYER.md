# Link play (v1.4, work in progress)

Two Game Boys, one cable (or two emulators with a network link cable).

## Status
- Link layer (`link.c`): done. Host drives the clock, guest answers. 64-byte full-duplex blocks, fragmented
  reliable messages, checksum and resend. Waits use the serial interrupt + `halt`, never polling SB/SC
  (gambatte's network link corrupts reads taken mid-transfer).
- Game start (`scr_link.c`, `game_new`): host picks race and options as usual, then START GAME waits for a guest.
  The host deals the galaxy; the guest receives the whole Game struct and becomes the other human race.
- Turn exchange (`mp_turn`): done for the basic case. Guest sends planets, fleets, treasury/research choice and designs;
  host merges, runs the turn, deals the whole Game back. The AI skips the guest (`is_human`).
- Race pick (`scr_link.c`): connect, 1d20 each (ties reroll), winner picks a race first, loser picks from the rest.
- Diplomacy per human: the host keeps the guest's view of the AI races in `gp` (rel, attitude, contact, pending
  encounter). After the host's own turn it runs `guest_pass` (roles and `gp` swapped, same code) so AI races meet,
  demand and offer to the guest too. The Game goes out in the guest's point of view; the guest's decisions
  (relations, attitude, techs, credits) come back with its orders. Fights use the right side's war state (`at_war`).
- Offers between the humans: peace, trade (their tech for up to 4 of yours plus credits) and war. A proposal is
  queued from the diplomacy / trade screens, goes out with the orders, reaches the other player as an encounter at
  the start of their next turn, and their answer goes out with their next orders; the host settles it (relation,
  tech and credits) and the proposer gets a notice the turn after. War needs no answer and applies at once.
- NOT done yet: AI-to-AI alliance asks aimed at the
  guest, anti-idle rating for the guest, council vote with both, battle replays on the guest, disconnects, saves.

## Test rig
Two emulator instances joined by a socket pair, paced to real time (`PACE=ms` per frame). Unpaced runs drift
apart and time out; that is a rig artefact.

## Plan for turns
Each side plays its own turn on its own copy. End turn: guest sends its planets, fleets, race state and designs;
host merges, runs the end-of-turn processing, and sends the full Game back.

## Trying it (RetroArch + Gambatte network link, or any emulator with gambatte-style network serial)
1. Load the same `.gbc` in two emulator instances. In Core Options set GB Link Mode to Network Server on one and
   Network Client on the other (same port, client points at the server's IP).
2. Game side is independent of server/client: on one Game Boy pick LINK PLAY, HOST A GAME; on the other, JOIN A GAME.
   Hosting freezes that emulator until the other side is also in the link screen: the master clock waits for a slave.
3. Both players roll; winner picks a race, loser picks; the host chooses map and options and presses START GAME.
4. Play normally; END TURN waits for the other player. If the link drops you see LINK LOST and the game goes on solo.
Speed: a turn moves about 3 KB. On a real cable that is a few seconds; in a netplay emulator every byte waits for
the other emulator's next frame, so expect around a minute per turn. FAST mode (both GBC) is not needed there.
