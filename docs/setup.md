# Setup

## Project64 1.6
Use a patch from the `Patches/EMU` folder.

### Game settings
**Options > Settings**, then the settings of this game (untick **Hide advanced settings** first):

| Setting | Value |
|---|---|
| Memory Size | 8 MB |
| Default Save type | FlashRam |
| Counter Factor | 1 |

### Ghost Bridge
Saving ghosts and settings on the emulator needs Louis' **Ghost Bridge** plugin. It comes with Louis' Ascension
download, not with Ascension DX. Install it as its `INSTALL.txt` says.

### Ghost Pager
The Ghost Bridge lists at most 64 ghosts. Ghost Pager shows all of them. With Project64 closed, in the `Plugin` folder:

1. Rename `RSP.dll` (the Ghost Bridge) to `ghost_bridge_inner.dll`.
2. Copy `GhostPager/ghost_pager.dll` from the ZIP there and name it `RSP.dll`.

To undo, delete `RSP.dll` and rename `ghost_bridge_inner.dll` back.

## Console
Use a patch from the `Patches/Console` folder and copy the patched ROM to your SummerCart64.

## Back up your data
On the emulator, ghosts and settings are in `emu_ghosts` next to `Project64.exe`. Copy that folder now and then.
