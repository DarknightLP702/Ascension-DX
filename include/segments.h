#ifndef SEGMENTS_H
#define SEGMENTS_H

#include "config.h"

/*
 * Memory addresses for segments. Ideally, this header file would not be
 * needed, and the addresses would be defined in sm64.ld and linker-inserted
 * into C code. However, there are some cases where that would not match, where
 * addresses are loaded using lui/ori rather than lui/addiu.
 * To avoid duplication, this file is included from sm64.ld. We make sure not
 * to cast the addresses to pointers in this file, since that would be invalid
 * linker script syntax.
*/

#define SEG_START         0x8005C000

#define SEG_FRAMEBUFFERS_SIZE (2 * SCREEN_WIDTH * SCREEN_HEIGHT * 3)
#define SEG_GODDARD_POOL_OFFSET 0x52000 // Offset from right side of pool
#define SEG_GODDARD       (SEG_POOL_END - SEG_GODDARD_POOL_OFFSET)

#ifndef USE_EXT_RAM /* Default: Runs out of memory quickly when importing custom assets. */

#define RDRAM_END         0x80400000

#define SEG_POOL_START    SEG_START
#define SEG_POOL_SIZE     0x165000
#define SEG_POOL_END      (SEG_POOL_START + SEG_POOL_SIZE)

#define SEG_BUFFERS       SEG_POOL_END

#ifdef VERSION_EU
#define SEG_ENGINE        0x8036FF00
#else
#define SEG_ENGINE        0x80378800
#endif

#define SEG_FRAMEBUFFERS  (RDRAM_END - SEG_FRAMEBUFFERS_SIZE)

#else /* USE_EXT_RAM — practice fork */

/*
 * The game itself keeps the RETAIL 4 MB memory map: zbuffer, pool, buffers,
 * main, engine and framebuffers all sit at their retail addresses, so the
 * RDRAM access pattern — and with it the lag-frame behavior — is identical
 * to a vanilla cart. (The old floating USE_EXT_RAM layout moved the pool and
 * framebuffers into the Expansion Pak, which made the RDP measurably FASTER
 * than vanilla = missing lag frames.)
 *
 * The Expansion Pak holds ONLY practice-private regions: the practice
 * code/data segment at its base and the savestate slots at its top. The
 * game pool never touches 0x80400000+.
 */

#define RDRAM_END         0x80400000

#define SEG_POOL_START    SEG_START
#define SEG_POOL_SIZE     0x165000
#define SEG_POOL_END      (SEG_POOL_START + SEG_POOL_SIZE)

#define SEG_BUFFERS       SEG_POOL_END

#ifdef VERSION_EU
#define SEG_ENGINE        0x8036FF00
#else
#define SEG_ENGINE        0x80378800
#endif

#define SEG_FRAMEBUFFERS  (RDRAM_END - SEG_FRAMEBUFFERS_SIZE)

/* Expansion Pak map (0x80400000..0x80800000). Only the two practice segments are
   placed by the linker; every other region is a bare address in the practice code.
   So all of them are listed here, and sm64.ld plus the size checks next to each
   user fail the build when two regions would overlap.

     80400000  practice segment: code, data, .bss
     80468000  race recording (ghost.h)                   0x76000
     804DE000  ghost browser lists (practice_menu.c)       0x6000
     804E4000  pet models (pets.c)                        0x1C000
     80500000  tinted Mario copy (ghost.h), also scratch while a pet loads
     80538000  ghost bridge mailbox, address fixed by the plugin (ghost_mbx.h)
     80539000  ghost bridge relay rings, address fixed by the plugin (ghost_relay.h)
     80540000  ghost recording and playback (ghost.h)    0x13B000
     80680000  savestate slots (savestates.c)            0x158000
     807D8000  practice_hi: .bss of practice_gfx.c and cap_emblem.c  */
#define EXPANSION_RAM_END  0x80800000
#define SEG_PRACTICE       0x80400000
#define GHOST_RACEREC_BASE 0x80468000
#define GHOST_RACEREC_SIZE 0x76000
#define GHOST_BROWSE_BASE  0x804DE000
#define PET_POOL           0x804E4000
#define PET_POOL_SIZE      0x1C000
#define GHOST_GROUP0_COPY  0x80500000
#define GHOST_GROUP0_SIZE  0x35378
#define PET_TMP_PACKED     (GHOST_GROUP0_COPY + 0x24000)
#define GHOST_MBX_BASE     0x80538000
#define GHOST_RELAY_BASE   0x80539000
#define GHOST_BASE         0x80540000
#define GHOST_SIZE         0x13B000
#define SAVESTATE_BASE     0x80680000
#define SAVESTATE_RESERVE  0x158000
#define SEG_PRACTICE_HI    0x807D8000

#endif

#endif // SEGMENTS_H
