# Version history

Versioning: `MAJOR.MINOR.PATCH`. A new feature raises the minor number, a fix or small improvement the patch number.

## v1.5.0

- **CHALLENGE:** lock long jump, double jump, triple jump, side flip, backflip, wall kick, dive, ground pound or kick
- **Run mode** plays like the original (intro, music, Lakitu) with your challenge, pets, items and, if you like, your skin
- **PRACTICE > L + R:** a second reset of your choice or a random level; **REVERSE DOOR**
- **STAGE > START CAP, SWIM POWER, FIXED RNG**
- **TIMER:** slide kick, ride and 1UP values
- **SAVE FILE:** 16, 70 and 120 star route files match Usamune
- Settings carry over from older versions

## v1.4.0

- **New menu:** pages PRACTICE, TIMER, HUD, STAGE, SAVE FILE, GHOSTS, LOOKS, SETTINGS, a star as cursor, a help line, and the whole picture dimmed behind it
- **Controls:** D-pad left / right change values, A switches, deleting and overwriting ask once more
- **Modes** (SETTINGS > MODES): STAR PRACTICE, STAGE RTA and CUSTOM; switching off brings your settings and save file back
- **HUD > STYLE > OUTLINE:** black edge around HUD text, so the timer stays readable on white
- Level select: MC, WC, VC, CLOUD and AQUA; **FULL NAMES** writes level names out
- **ATTEMPTS** moved to HUD, START COINS / REDS and STAR JUMP to PRACTICE, CUSTOMIZE is now LOOKS
- Fixed: TTC CLOCK and WDW WATER stay as chosen
- Fixed: the pet cap sits right on the penguin, MIPS, mole, bat and owl
- Settings carry over from older versions

## v1.3.0

- **TIMER > ATTEMPTS**: successes and attempts per star on the HUD, until power off
- Fixed: **DDD SUB** no longer changes the save file (SPAWN removed the Bowser 2 progress)
- Settings carry over from older versions

## v1.2.5

- While Mario rides a shell, on land or under water, Ukiki, MIPS and the mole follow on a mini shell of their own

## v1.2.4

- Fixed: the following penguin now slides on its belly while Mario rides a shell

## v1.2.3

- **CUSTOMIZE > MARIO** has a **SHADOW** value for every colour: 0 = no shadow, 50 = normal, 100 = black

## v1.2.2

- Fixed: the following pet could vanish after entering a sub-area, or start a level from its old path or inside Mario
- **HUD > FPS** shows the frames drawn per second
- New menu **CUSTOMIZE > PETS AND ITEMS** (was PETS, now below MARIO) with HOLD ITEM, PET ON MARIO, FOLLOW PET and PET CAP
- The pet cap shows your cap letter; **PET LETTER** gives the pets their own
- **MARIO CAP TOO**: Mario keeps his cap while the pet wears one

## v1.2.1

- **GHOSTS > ONLINE** is hidden: there is no server behind it at the moment

## v1.2.0 – Pets Update

Played during development with the JP emulator patch in Project64 1.6; the US console patch was tried in an emulator. Nothing in this
version has been tested on a real N64.

- **CAP IN HAND** is now **HOLD ITEM**: cap, 2 caps, star, 1UP, key, red coin,
  penguin, Ukiki, MIPS, Boo, mole, bat or owl, looks only. A really carried object
  (Bob-omb, box) stays visible; 1UP and red coin stay on the camera's side
- As a hold item the small penguin, Ukiki, MIPS and owl sit on Mario's shoulder and
  the mole on his head; the key is gripped like the cap
- New page **CUSTOMIZE > PETS** with FOLLOWER and PET CAP
- New setting **FOLLOWER**: a penguin, Ukiki, MIPS, Boo, mole, bat or owl follows
  Mario's path (Boo floats, the mole hops, the bat flies beside him)
- The following penguin slides on its belly on B, in the air and on slides
- The held Power Star spins and wobbles
- While Mario flies, Ukiki, MIPS and the mole ride on Mario's back; in water MIPS
  and the mole do, Ukiki paddles along lying flat and the penguin swims behind
- Followers flip along when Mario backflips or side flips
- Followers stay on top of the ground on slopes and ledges; MIPS and the sliding
  penguin lean with the slope
- Pet hotkeys on controller port 2: A switches to the next follower, B switches the
  pet cap (off, head, back). On an emulator, bind any two keys, for example N and M.
  With LOAD METHOD on 4x C, D-pad Up and Z + Up do the same on controller 1
- **Run mode**: hold Z when pressing Start on the title screen. No menu, savestates,
  L reset or stage cheats until the game is reset; the pet and item hotkeys still work
- Item hotkeys: controller port 2 Z (next) and R (previous); in run mode also D-pad
  Right and Left
- New setting **PET CAP**: the held or following pet wears Mario's cap on its
  head or strapped to its back, in your cap colour; Mario goes without it
- Pets appear in every level: only the chosen models are loaded from your own
  ROM into Expansion RAM, the patch contains no extra game assets. Loading waits
  while a ghost race or replay runs
- Pets and items cost little time: 0.02 to 0.06 ms of game logic per frame, plus up to 1.7 ms for drawing
  the most detailed ones (measured in an emulator). Choosing a pet can drop a frame or two while it loads
- Fixed: with CAP IN HAND, a carried Bob-omb or box was invisible and the throw
  position (HOLP) did not update
- Online ghosts are out for now: the website behind them is gone. The menu entry
  ONLINE is still there, leave it OFF
- Spawn displacement: also cleared on ghost race/replay restarts and menu warps
  (not tested in Rainbow Ride yet)

## v1.1.0 – Ghost and Comfort Update

The first release of Ascension DX. Played with the JP emulator patch in Project64 1.6. The US and the console patches
are built from the same code but have not been played.

- New setting **CUSTOMIZE > MARIO > CAP IN HAND** (looks only)
- New setting **CUSTOMIZE > MARIO > STAR JUMP**: the 120-star triple jump
- New ghost save mode **RECORD**: saves only a new best time and never asks
- Your CUSTOM Mario colours are kept when you try a PRESET: switch back to
  CUSTOM to get them again
- Number settings (colours etc.): **C-Up / C-Down** change them by 10
- **PRESETS > CUSTOM** now stays saved on Project64
- **SAVE GHOST?** now starts on NO
- Warping from the menu during the star dance no longer leaves SAVE GHOST? behind
- The ghost list shows all your ghosts, not just 64 (Project64: needs Ghost Pager,
  see tools/ghost_pager)
- Autosaved ghosts are no longer lost when you reset or leave the level right
  after a run
- Fixed spawning off to the side after an L-reset on a moving platform (JP)
