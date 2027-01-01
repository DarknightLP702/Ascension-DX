![Ascension DX: a Super Mario 64 practice ROM](docs/images/banner.jpg)

# Ascension DX v1.5.0

A Super Mario 64 practice ROM for Project64 and for console (N64 with SummerCart64). Ascension DX continues
[Ascension](https://github.com/csx-ally/Ascension) by Louis. You get it as a patch for your own ROM.

It takes a few minutes to set up: see the [quick start](#quick-start).

## What it does
- **Modes:** STAR PRACTICE, STAGE RTA or your own CUSTOM settings, one switch each.
- **Practice:** instant L-reset (level, warp, star), savestates, RTA and section timers, stage scenarios, attempt counter.
- **Challenge:** lock single moves, for example no long jump.
- **Ghosts:** record, replay and race them, stored on SD (console) or on your PC (emulator).
- **Pets:** seven creatures from the game follow you through every level.
- **Customize:** HUD, fonts, Mario colours with their shadows, cap letter, presets that stay saved.
- **JP and US**, for console and emulator.

<table>
<tr>
<td><img src="docs/images/cap-in-hand.jpg" alt="Mario in custom colours with his cap in his hand"><br>Your own Mario, with the cap in his hand</td>
<td><img src="docs/images/menu-mario.jpg" alt="Menu page MARIO with colour values"><br>Colours for every part, in steps of 1 or 10</td>
</tr>
<tr>
<td><img src="docs/images/menu-timer.jpg" alt="Menu page TIMER"><br>Timers for stars, sections and full runs</td>
<td><img src="docs/images/level-select.jpg" alt="Level select in the menu"><br>Warp to any level from the menu</td>
</tr>
</table>

## Pets
![Ukiki, MIPS, Boo and the bat following Mario](docs/images/pets.jpg)

Pick one under LOOKS > PETS AND ITEMS > **FOLLOW PET**. They are for looks only and work in every level.

| Pet | On foot | Mario flies | Mario swims | Carried (PET ON MARIO) |
|---|---|---|---|---|
| Penguin | walks, slides on its belly on **B**, in the air, on slides and while Mario rides a shell | trails behind on its belly | swims behind | on the shoulder |
| Ukiki | walks | clings to Mario's back | paddles along | on the shoulder |
| MIPS | hops | clings to Mario's back | clings to Mario's back | on the shoulder |
| Boo | floats | floats | floats | in the hand |
| Mole | hops | clings to Mario's back | clings to Mario's back | on the head |
| Bat | flies beside Mario | flies | flies | in the hand |
| Owl | flies | flies | flies | on the shoulder |

While Mario rides a shell, on land or under water, Ukiki, MIPS and the mole follow on a **mini shell** of their own.

**PET CAP** puts Mario's cap on the pet's head or back, in your cap colour. The pet's cap shows Mario's cap letter, or its own with **PET LETTER**. With **MARIO CAP TOO** on, Mario keeps wearing his.

### Hotkeys
Change pets and items without opening the menu:

| | Controller 2 | Controller 1 |
|---|---|---|
| Next pet | A | D-pad Up * |
| Pet cap: off, head, back | B | Z + D-pad Up * |
| Next / previous item | Z / R | D-pad Right / Left, in run mode only |

\* In run mode, with savestates off, or with PRACTICE > LOAD METHOD on 4x C. The hotkeys are off in STAGE RTA.

In Project64 you can put controller 2 on the keyboard: Options > Configure Controller Plugin > Controller 2, tick
"plugged in", then for example A = N, B = M, Z = J, R = K. Load the ROM again afterwards.

### Run mode
Hold **Z** and press **Start** on the title screen. A list appears on the file select: keep your Mario skin or not
(**MARIO SKIN**) and pick locked moves; close it with **B**, **L** or **Start**. The game then plays like the original,
with intro, music and Lakitu. Only your challenge, pets, items and skin are on; the menu, savestates, L-reset, ghosts,
timers and stage options stay off until you restart the game. It is still a practice ROM, so not for leaderboard runs.

## Challenge
The **CHALLENGE** page locks single moves: long jump, double jump, triple jump, side flip, backflip, wall kick, dive,
ground pound and kick. A locked jump turns into a normal jump, the other moves do not start. Handy for a
"70 star, no long jump" run, in run mode or while practising.

## Menu and modes
Open the menu with **D-pad Down**. Pick a row with D-pad up and down, change its value with left and right (or switch it
with **A**), go back with **B**, close with **L**. **R** switches to the level select. A help line at the bottom says
what the selected page or entry does.

The pages are PRACTICE, TIMER, HUD, STAGE, SAVE FILE, CHALLENGE, GHOSTS, LOOKS and SETTINGS. Level names are short (MC, WC, VC,
CLOUD, AQUA); **SETTINGS > MENU > FULL NAMES** writes them out.

**SETTINGS > MODES** has ready-made setups:

- **STAR PRACTICE:** timers, L-reset, savestates and a 120 star file.
- **STAGE RTA:** follows the Stage RTA rules on speedrun.com (RTA timer and L to the star select, practice features off).
  Ascension DX is not an approved leaderboard ROM; ask the moderators before you submit a run with it.
- **CUSTOM:** your own setup, stored with **SAVE AS CUSTOM**.

Switching a mode off brings your own settings and your own save file back.

## New in DX
- [**Challenge**](#challenge): lock single moves
- **L + R** (PRACTICE): a second reset of your choice, or a random level; **REVERSE DOOR** for the other side of a door
- **STAGE > START CAP, SWIM POWER, FIXED RNG**, and **TIMER** values for slide kick, ride and 1UP
- **SAVE FILE** route files (16, 70 and 120 star) matching Usamune
- **HOLD ITEM** (cap, 2 caps, star, 1UP, key or red coin in Mario's hand, looks only; LOOKS > PETS AND ITEMS) and **STAR JUMP**, the 120-star triple jump (PRACTICE)
- [**Run mode**](#run-mode) (hold Z + Start on the title screen): the original game with your challenge, pets, items and skin
- [**Pets**](#pets) in every level (LOOKS > PETS AND ITEMS): a follower that can wear Mario's cap, loaded from your own ROM
- Ghost save mode **RECORD**: saves only a new best time and never asks
- **All your ghosts** in the list, not just 64 (emulator, with Ghost Pager)
- **MODES > CUSTOM** and your own Mario colours stay saved
- **TIMER > RTA TIMER**, **HUD > ATTEMPTS** (successes and attempts per star) and an **OUTLINE** that keeps HUD text readable on white
- **C-Up / C-Down** change numbers by 10
- Fixes for spawning off to the side after an L-reset, lost autosaves and the **SAVE GHOST?** prompt

All changes are in the [version history](VERSION_HISTORY.md).

## Quick start
1. Download the ZIP of the [latest release](https://github.com/DarknightLP702/Ascension-DX/releases/latest) and extract it.
2. Patch your own, clean Super Mario 64 ROM (`.z64`) with the `.bps` file for your setup, for example with
   [Floating IPS](https://github.com/Alcaro/Flips/releases) or [Rom Patcher JS](https://www.marcrobledo.com/RomPatcher.js/).
3. **Emulator:** set up Project64 1.6 as described in [Setup](docs/setup.md).
   **Console:** copy the patched ROM to your SummerCart64.

The ROMs the patches are made for:

| ROM | SHA-1 |
|---|---|
| Super Mario 64 (Japan) | `8a20a5c83d6ceb0f0506cfc9fa20d8f438cafe51` |
| Super Mario 64 (USA) | `9bef1128717f958171a4afac3ed78ee2bb4e86ce` |

## Updating
Patch your **clean** ROM with the new `.bps` file and give it the same file name as before. Your ghosts and settings
stay where they are.

## Building
The repository contains **no ROMs and no extracted game assets**. Put your own legally dumped ROM in the repository
root as `baserom.jp.z64` or `baserom.us.z64` and build on Linux or WSL, from a path without spaces:

```sh
make VERSION=jp COMPARE=0 PRACTICE_EMU=1 -j$(nproc)   # emulator (Project64)
make VERSION=jp COMPARE=0 -j$(nproc)                  # console
```

Use `VERSION=us` for the US ROM. The result is in `build/<version>/` (emulator builds: `build/<version>_emu/`). The
toolchain is the one of the [sm64 decompilation](https://github.com/n64decomp/sm64). The practice code is in
[`src/game/practice/`](src/game/practice).

The Ghost Bridge (in the release ZIP, with permission) is Louis'. Its source is not part of this repository.

## Credits
- Louis ([csx-ally](https://github.com/csx-ally)) for Ascension and the Ghost Bridge
- [n64decomp/sm64](https://github.com/n64decomp/sm64) for the decompilation
- Inspired by the Usamune practice ROM

## License
Changes made in Ascension DX: [MIT](LICENSE), Copyright (C) 2026 DarknightLP702. The code taken over from Ascension and
the sm64 decompilation was published under [CC0 1.0](LICENSE-CC0.md).

This project is not affiliated with or endorsed by Nintendo. Super Mario 64 is a trademark of Nintendo. You must own
the game to build and use this ROM.
