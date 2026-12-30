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
Saving ghosts and settings on the emulator needs Louis' **Ghost Bridge** plugin. It is in the release ZIP, with
Louis' permission. Already installed? Keep it. Otherwise, with Project64 closed, in the `Plugin` folder:

1. Rename your `RSP.dll` to `RSP_real.dll`.
2. Copy `GhostBridge_DLL/ghost_bridge_rsp.dll` from the ZIP there and name it `RSP.dll`.
3. Copy `GhostBridge_DLL/ghost_bridge.ini` there. It must say `real_rsp=RSP_real.dll` (the name of your old plugin).

A black screen means the name after `real_rsp=` is wrong. A Project64 savestate locks ghost recording until you restart
Project64; the ROM's own savestates do not.

Online ghosts are not available at the moment. Leave **ONLINE** in the GHOSTS menu **OFF**: while it is on, ghosts are
not saved on your PC.

### Ghost Pager
The Ghost Bridge lists at most 64 ghosts. Ghost Pager shows all of them. With Project64 closed, in the `Plugin` folder:

1. Rename `RSP.dll` (the Ghost Bridge) to `ghost_bridge_inner.dll`.
2. Copy `GhostPager/ghost_pager.dll` from the ZIP there and name it `RSP.dll`.

To undo, delete `RSP.dll` and rename `ghost_bridge_inner.dll` back.

## Console
Use a patch from the `Patches/Console` folder and copy the patched ROM to your SummerCart64.

## Back up your data
On the emulator, ghosts and settings are in `emu_ghosts` next to `Project64.exe`. Copy that folder now and then.
