#ifndef GHOST_RECORDS_H
#define GHOST_RECORDS_H

#include <PR/ultratypes.h>

/* Best time per course / star / timing method, for GHOSTS > SAVE > RECORD.
   EMU builds keep it across restarts; console builds only until power-off. */
s32  ghost_records_is_best(s32 course, s32 method, s32 stars, s32 frames);
void ghost_records_note(s32 course, s32 method, s32 stars, s32 frames);
void ghost_records_tick(void);

/* EMU: storage for the PRESETS > CUSTOM slot (384 bytes, NULL while loading) */
u8  *ghost_records_preset(void);
void ghost_records_preset_changed(void);

#endif
