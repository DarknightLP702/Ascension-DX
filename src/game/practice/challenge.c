/* PRACTICE > CHALLENGE: lock single moves.
 *
 * Every change of Mario's action goes through set_mario_action; its entry asks
 * here first (practice_trampolines.s). A locked move becomes what the game does
 * without it: the jumps turn into a normal jump, the others simply do not start
 * (the button press is taken away for this frame). */
#include "config.h"
#if PRACTICE_ROM

#include <ultra64.h>
#include "sm64.h"
#include "types.h"
#include "../game_init.h"
#include "challenge.h"
#include "practice_gfx.h"

#define BAN_REJECT 0xFFFFFFFF   /* keep the action, set_mario_action says TRUE */

s32 gBan[BAN_COUNT];

static const char *const sBanShort[BAN_COUNT] = {
    "LJ", "DJ", "TJ", "SF", "BF", "WK", "DIVE", "GP", "KICK"
};

s32 challenge_on(void) {
    s32 i;
    for (i = 0; i < BAN_COUNT; i++) {
        if (gBan[i]) return TRUE;
    }
    return FALSE;
}

u32 practice_challenge_filter(struct MarioState *m, u32 action) {
    static u32 sFrame;
    static s32 sRejects;
    u16 taken;

    if ((action == ACT_LONG_JUMP && gBan[BAN_LJ])
        || (action == ACT_DOUBLE_JUMP && gBan[BAN_DJ])
        || (action == ACT_TRIPLE_JUMP && gBan[BAN_TJ])
        || (action == ACT_SIDE_FLIP && gBan[BAN_SIDEFLIP])
        || (action == ACT_BACKFLIP && gBan[BAN_BACKFLIP])) {
        return ACT_JUMP;
    }

    if (action == ACT_DIVE && gBan[BAN_DIVE]) {
        taken = INPUT_B_PRESSED;
    } else if (action == ACT_GROUND_POUND && gBan[BAN_POUND]) {
        taken = INPUT_Z_PRESSED;
    } else if ((action == ACT_JUMP_KICK || action == ACT_SLIDE_KICK) && gBan[BAN_KICK]) {
        taken = INPUT_B_PRESSED | INPUT_A_DOWN;
    } else if (action == ACT_WALL_KICK_AIR && gBan[BAN_WALLKICK]
               && !(m->action & ACT_FLAG_ON_POLE)   /* jumping off a pole stays */
               && (m->action == ACT_AIR_HIT_WALL || m->prevAction == ACT_AIR_HIT_WALL)) {
        taken = INPUT_A_PRESSED;
    } else {
        return action;
    }

    /* the caller runs again after a TRUE; never let that become endless */
    if (sFrame != gGlobalTimer) {
        sFrame = gGlobalTimer;
        sRejects = 0;
    }
    if (++sRejects > 8) return action;

    m->input &= ~taken;
    if (action == ACT_WALL_KICK_AIR) {
        m->faceAngle[1] -= 0x8000;      /* the caller has already turned him */
        if (m->action == ACT_AIR_HIT_WALL && m->vel[1] > 0.0f) {
            m->vel[1] = 0.0f;
        }
    }
    return BAN_REJECT;
}

/* the file select reads the pad too (as "player 3", a copy of player 1).
   Player 1 keeps buttonDown: without it every held frame counts as a new press. */
void challenge_swallow_input(void) {
    struct Controller *c = gPlayer1Controller;
    s32 i;
    for (i = 0; i < 2; i++, c = gPlayer3Controller) {
        c->rawStickX = c->rawStickY = 0;
        c->stickX = c->stickY = c->stickMag = 0.0f;
        c->buttonPressed = 0;
    }
    gPlayer3Controller->buttonDown = 0;
}

/* what is locked, bottom middle, so a video of a run shows it */
void challenge_render(void) {
    char text[32];
    s32 i, n = 0, count = 0;
    const char *s;

    for (i = 0; i < BAN_COUNT; i++) count += gBan[i] != 0;
    if (count == 0) return;
    for (s = (count > 4) ? "CHALLENGE" : "NO"; *s; s++) text[n++] = *s;
    for (i = 0; i < BAN_COUNT && count <= 4; i++) {
        if (!gBan[i]) continue;
        text[n++] = ' ';
        for (s = sBanShort[i]; *s; s++) text[n++] = *s;
    }
    text[n] = '\0';
    pgfx_str(160 - pgfx_strw(text) / 2, 12, text);
}

#endif
