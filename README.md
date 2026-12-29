# Ascension DX

A Super Mario 64 practice ROM for console (N64 + SummerCart64) and emulator
(Project64). Ascension DX continues
[Ascension](https://github.com/csx-ally/Ascension) by Louis (csx-ally) and is
built on the [sm64 decompilation](https://github.com/n64decomp/sm64).

**Status:** in development, no release yet.

## Features

Inherited from Ascension:

- Instant L-reset (level / warp / star), savestates, RTA and section timers
- Ghost recording, replay and racing, with ghosts stored on SD (console) or via
  the Ghost Bridge plugin (emulator)
- Online mode: upload, browse and race ghosts from the community database
- Practice menu with stage scenarios, HUD and font options
- JP and US versions, each as a console and an emulator build

Planned for 1.1:

- Setting for the star triple jump
- Setting for holding the cap in hand
- Fix for spawn displacement in Rainbow Ride and Bowser in the Dark World

The Ghost Bridge program and plugin and the online server are not part of this
repository.

## Building

**This repository contains no ROMs and no extracted game assets.** Place your own
legally dumped base ROM in the repository root:

```
baserom.jp.z64   and/or   baserom.us.z64
```

Assets are extracted from it automatically on the first `make`. Build on Linux or
WSL, from a path without spaces:

```sh
make VERSION=jp COMPARE=0 -j$(nproc)                  # JP console
make VERSION=us COMPARE=0 -j$(nproc)                  # US console
make VERSION=jp COMPARE=0 PRACTICE_EMU=1 -j$(nproc)   # JP emulator (PJ64)
make VERSION=us COMPARE=0 PRACTICE_EMU=1 -j$(nproc)   # US emulator (PJ64)
```

Output: `build/<version>/sm64.<version>.z64` (practice patches applied). See the
[sm64 decompilation](https://github.com/n64decomp/sm64) for the toolchain.

All practice code lives in `src/game/practice/`.

The ghost billboard texture in this repository is a placeholder sprite
(`src/game/practice/ghost_mario_tex.h`).

## Credits

- Louis ([csx-ally](https://github.com/csx-ally)) for Ascension
- [n64decomp/sm64](https://github.com/n64decomp/sm64) for the decompilation
- Inspired by the Usamune practice ROM

## License

Changes made in Ascension DX are Copyright (C) 2026 DarknightLP702 and licensed
under the [GNU GPL v3](LICENSE) or later. The code taken over from Ascension and
the sm64 decompilation was published under [CC0 1.0](LICENSE-CC0.md) and remains
available under it in those repositories.

This project is not affiliated with or endorsed by Nintendo. Super Mario 64 is a
trademark of Nintendo. You must own the game to build and use this ROM.
