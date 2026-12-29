# Ghost Pager

The Ghost Bridge plugin returns at most 64 ghosts per LIST request. Ghost Pager
is a small RSP plugin for Project64 1.6 that sits in front of it, answers LIST
itself in pages of 64 and passes everything else through.

    Project64 -> RSP.dll (Ghost Pager) -> ghost_bridge_inner.dll -> real RSP

Build: `i686-w64-mingw32-gcc -shared -O2 -static-libgcc -o ghost_pager.dll ghost_pager.c`

Install (Project64 closed), in the `Plugin` folder:

1. Rename `RSP.dll` (the Ghost Bridge) to `ghost_bridge_inner.dll`.
2. Copy `ghost_pager.dll` there as `RSP.dll`.

To undo, delete `RSP.dll` and rename `ghost_bridge_inner.dll` back.
