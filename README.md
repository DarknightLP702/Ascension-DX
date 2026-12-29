# Ascension DX

A Super Mario 64 practice ROM for Project64 and for console (N64 with
SummerCart64). Ascension DX continues
[Ascension](https://github.com/csx-ally/Ascension) by Louis.

**Status:** version 1.1 is in testing. There is no download yet.

## What it does

- Instant L-reset (level, warp, star), savestates, RTA and section timers
- Ghosts: record, replay and race them, stored on SD (console) or on your PC
  through the Ghost Bridge plugin (emulator)
- Online mode: upload, browse and race ghosts from the community database
- Practice menu with stage scenarios, HUD and font options
- JP and US versions

What 1.1 changes is listed in the [version history](VERSION_HISTORY.md).

## Building

This repository contains **no ROMs and no extracted game assets**. Put your own
legally dumped ROM in the repository root:

```
baserom.jp.z64   and/or   baserom.us.z64
```

Build on Linux or WSL, from a path without spaces:

```sh
make VERSION=jp COMPARE=0 PRACTICE_EMU=1 -j$(nproc)   # emulator (Project64)
make VERSION=jp COMPARE=0 -j$(nproc)                  # console
```

Use `VERSION=us` for the US ROM. The result is `build/<version>/sm64.<version>.z64`
(emulator builds: `build/<version>_emu/`). The toolchain is the one of the
[sm64 decompilation](https://github.com/n64decomp/sm64). The practice code is in
[`src/game/practice/`](src/game/practice).

The Ghost Bridge program and plugin and the online server are not part of this
repository.

## Credits

- Louis ([csx-ally](https://github.com/csx-ally)) for Ascension
- [n64decomp/sm64](https://github.com/n64decomp/sm64) for the decompilation
- Inspired by the Usamune practice ROM

## License

Changes made in Ascension DX: [MIT](LICENSE), Copyright (C) 2026 DarknightLP702.
The code taken over from Ascension and the sm64 decompilation was published under
[CC0 1.0](LICENSE-CC0.md).

This project is not affiliated with or endorsed by Nintendo. Super Mario 64 is a
trademark of Nintendo. You must own the game to build and use this ROM.
