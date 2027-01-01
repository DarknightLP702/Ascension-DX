#ifndef PRACTICE_CHALLENGE_H
#define PRACTICE_CHALLENGE_H

#include <PR/ultratypes.h>

/* PRACTICE > CHALLENGE: moves that are locked for challenge runs */
enum { BAN_LJ, BAN_DJ, BAN_TJ, BAN_SIDEFLIP, BAN_BACKFLIP, BAN_WALLKICK, BAN_DIVE,
       BAN_POUND, BAN_KICK, BAN_COUNT };

extern s32 gBan[BAN_COUNT];
s32 challenge_on(void);
void challenge_render(void);
void challenge_swallow_input(void);

#endif
