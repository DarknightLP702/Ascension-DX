/* Best-time table behind GHOSTS > SAVE > RECORD.

   The table is stored through the Ghost Bridge SETSAVE / SETLOAD commands with
   region 'E', i.e. in emu_ghosts\EU\SETTINGS.BIN. That keeps it out of the JP/US
   SETTINGS.BIN, which older ROMs read into a much smaller buffer.
   Layout: "DXRB", u16 count, u16 0, then count * { key, stars, u16 frames }.

   The same file carries DX's PRESETS > CUSTOM slot behind the table (the PJ64
   eeprom is too small for it): REC_SIZE bytes of table, then PRESET_OLD bytes.
   The rest of the preset (DX 1.3) sits in the last bytes of the table. The file
   must not grow: SETLOAD ignores our length and copies all of it, so a longer one
   would run past the buffer of 1.2.x. */
#include <ultra64.h>
#include "config.h"
#include "ghost.h"
#include "ghost_mbx.h"
#include "ghost_records.h"

#define REC_SIZE  2048                  /* plugin limit is 4096 */
#define REC_MAX   ((REC_SIZE - 8) / 4)  /* what 1.2.x may have filled */

#define PRESET_SIZE 512                 /* = PSET_BUF_SIZE */
#define PRESET_OLD  384                 /* = PSET_OLD_SIZE */
#define TAIL_SIZE   (PRESET_SIZE - PRESET_OLD)
#define TAIL_POS    (REC_SIZE - TAIL_SIZE)
#define REC_NEW_MAX ((TAIL_POS - 8) / 4)

ALIGNED8 static u8 sRec[REC_SIZE + PRESET_SIZE];

#if PRACTICE_EMU
static s32 sState = 0;                  /* 0 not loaded, 1 loading, 2 ready */
static s32 sWait  = 0;
static s32 sDirty = 0;
#endif

static u8 rec_key(s32 course, s32 method) {
    return (u8) ((course & 0x1F) | ((method & 3) << 5) | (GHOST_REGION == 0 ? 0x80 : 0));
}

static s32 rec_count(void) {
    s32 n = (sRec[4] << 8) | sRec[5];
    return (n <= REC_MAX) ? n : 0;
}

static u8 *rec_find(u8 key, u8 stars) {
    s32 i, n = rec_count();
    for (i = 0; i < n; i++) {
        u8 *e = &sRec[8 + i * 4];
        if (e[0] == key && e[1] == stars) return e;
    }
    return NULL;
}

s32 ghost_records_is_best(s32 course, s32 method, s32 stars, s32 frames) {
    u8 *e = rec_find(rec_key(course, method), (u8) stars);
    return e == NULL || frames < ((e[2] << 8) | e[3]);
}

void ghost_records_note(s32 course, s32 method, s32 stars, s32 frames) {
    u8 key = rec_key(course, method);
    u8 *e;
    s32 n;

    if (!ghost_records_is_best(course, method, stars, frames)) return;
    e = rec_find(key, (u8) stars);
    if (e == NULL) {
        n = rec_count();
        if (n >= REC_NEW_MAX) return;
        e = &sRec[8 + n * 4];
        n++;
        sRec[4] = (u8) (n >> 8);
        sRec[5] = (u8) n;
    }
    e[0] = key;
    e[1] = (u8) stars;
    e[2] = (u8) (frames >> 8);
    e[3] = (u8) frames;
#if PRACTICE_EMU
    sDirty = 1;
#endif
}

#if PRACTICE_EMU
static void rec_submit(u32 cmd) {
    ghost_mbx_next('E', 0);             /* the EU folder, see above */
    ghost_mbx_submit(cmd, (u32) sRec & 0x1FFFFFFFu, REC_SIZE + PRESET_OLD);
}

/* preset tail: between its place in the file and the full image behind the table */
static void preset_tail(s32 save) {
    u8 *file = &sRec[TAIL_POS], *img = &sRec[REC_SIZE + PRESET_OLD];
    s32 i, fits = rec_count() <= REC_NEW_MAX;
    for (i = 0; i < TAIL_SIZE; i++) {
        if (!save)     img[i] = fits ? file[i] : 0;   /* pset_valid checks it */
        else if (fits) file[i] = img[i];
    }
}

static void rec_header(void) {
    sRec[0] = 'D'; sRec[1] = 'X'; sRec[2] = 'R'; sRec[3] = 'B';
}
#endif

#if PRACTICE_EMU
/* NULL until the file has been read, so nothing can overwrite it blindly. */
u8 *ghost_records_preset(void) {
    return (sState == 2) ? &sRec[REC_SIZE] : NULL;
}

void ghost_records_preset_changed(void) {
    sDirty = 1;                         /* written once the menu is closed */
}
#endif

/* Called every frame, after the mailbox was polled. Only uses it when idle. */
void ghost_records_tick(void) {
#if PRACTICE_EMU
    if (gMbxState != 0) return;          /* loaded even with ghosts off: presets */

    if (sState == 0) {
        if (++sWait < 60) return;       /* let the boot-time requests go first */
        rec_submit(GMBX_CMD_SETLOAD);
        sState = 1;
    } else if (sState == 1) {
        if (gMbxCmd == (s32) GMBX_CMD_SETLOAD && gMbxResult != -2) {
            /* no file yet, or not one of ours: start empty */
            if (gMbxResult != 0 || sRec[0] != 'D' || sRec[1] != 'X'
                || sRec[2] != 'R' || sRec[3] != 'B') {
                sRec[4] = 0; sRec[5] = 0;
            }
            rec_header();
            preset_tail(0);
            sState = 2;
        } else {
            sState = 0; sWait = 0;      /* timed out or replaced: ask again */
        }
    } else if (sDirty) {
        sDirty = 0;
        preset_tail(1);
        rec_submit(GMBX_CMD_SETSAVE);
    }
#endif
}
