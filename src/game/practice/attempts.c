#include <ultra64.h>
#include "config.h"
/* VANILLA-PURE translation-unit gate: under PRACTICE_ROM=0 this whole file
   compiles to nothing so no practice symbol can leak into the pure base. */
#if PRACTICE_ROM

/* An attempt is open from entering a course (or a reset) until it ends:
     star grabbed                          -> success + attempt
     reset, death or leaving the course    -> attempt
   Nothing is counted after a grab until the next one begins, nor for a run
   that loaded a savestate (until the next reset) or a ghost replay.
   Failures go to the star last grabbed in this course, or else to the one
   picked on the act selector. */

#include "attempts.h"
#include "practice_gfx.h"
#include "../area.h"
#include "../../../include/course_table.h"
#if PRACTICE_ENABLE_HUD_REPOSITION
#include "hud_reposition.h"
#endif
#if PRACTICE_ENABLE_GHOSTS
#include "ghost.h"
#endif

#define STARS 7
#define COUNT_MAX 999

extern struct DemoInput *gCurrDemoInput;

s32 gAttemptsOn = 0;

static u16 sWins[COURSE_MAX][STARS];
static u16 sTries[COURSE_MAX][STARS];
static s32 sCourse;              /* course of the current attempt, 0 = none */
static s32 sAct;
static s32 sStar;                /* star a failure counts for */
static s32 sShow;                /* star on the HUD */
static s32 sOpen;
static s32 sMenuWarp;

static s32 replaying(void) {
#if PRACTICE_ENABLE_GHOSTS
    if (ghost_replay_active()) return 1;
#endif
    return gCurrDemoInput != NULL;
}

static void count(s32 star, s32 win) {
    if (!gAttemptsOn || sCourse < 1 || sCourse > COURSE_MAX) return;
    if (star < 0 || star >= STARS) return;
    if (sTries[sCourse - 1][star] >= COUNT_MAX) return;
    sTries[sCourse - 1][star]++;
    if (win) sWins[sCourse - 1][star]++;
}

static void fail_open(void) {
    if (sOpen) count(sStar, 0);
    sOpen = 0;
}

static void act_target(void) {
    sAct = gCurrActNum;
    sStar = (sAct >= 1 && sAct < STARS) ? sAct - 1 : 0;
    sShow = sStar;
}

static void enter_course(void) {
    sCourse = gCurrCourseNum;
    act_target();
    sOpen = sCourse > 0;
}

void attempts_update(void) {
    if (replaying()) {
        sOpen = 0;
        return;
    }
    if (gCurrCourseNum != sCourse) {
        fail_open();             /* died or left */
        enter_course();
    } else if (gCurrActNum > 0 && gCurrActNum != sAct) {
        act_target();
    }
}

void attempts_retry(void) {
    if (replaying()) return;
    sMenuWarp = 0;
    fail_open();
    sOpen = sCourse > 0;
    sShow = sStar;
}

void attempts_menu_warp(void) {
    sMenuWarp = 1;
}

void attempts_spawned(void) {
    if (!sMenuWarp) return;
    sMenuWarp = 0;
    fail_open();
    enter_course();
}

void attempts_grab(s32 star, s32 noExit) {
    if (replaying() || !sOpen) return;
    count(star, 1);
    sShow = star;
    if (!noExit) {               /* 100 coin star: the run goes on */
        sStar = star;
        sOpen = 0;
    }
}

/* a loaded state is not a fair run: no success from it, no failure either */
void attempts_state_loaded(void) {
    sOpen = 0;
}

void attempts_clear(void) {
    s32 c, s;
    for (c = 0; c < COURSE_MAX; c++) {
        for (s = 0; s < STARS; s++) {
            sWins[c][s] = 0;
            sTries[c][s] = 0;
        }
    }
}

static s32 put_num(char *out, s32 v) {
    s32 n = 0;
    if (v >= 100) out[n++] = (char) ('0' + v / 100);
    if (v >= 10) out[n++] = (char) ('0' + (v / 10) % 10);
    out[n++] = (char) ('0' + v % 10);
    return n;
}

void attempts_render(void) {
    char buf[8];
    s32 n, x = 8, y = 120, wins = 0, tries = 0;
    s32 preview = 0;

    if (!gAttemptsOn) return;
#if PRACTICE_ENABLE_HUD_REPOSITION
    x += gHudOffX[HE_ATTEMPTS];
    y += gHudOffY[HE_ATTEMPTS];
    preview = gHudReposActive;
#endif
    if (sCourse >= 1 && sCourse <= COURSE_MAX && sShow >= 0 && sShow < STARS) {
        wins = sWins[sCourse - 1][sShow];
        tries = sTries[sCourse - 1][sShow];
    } else if (!preview) {
        return;
    }
    n = put_num(buf, wins);
    buf[n] = 0;
    buf[n++] = '/';
    n += put_num(buf + n, tries);
    buf[n] = 0;
    pgfx_str(x, y, buf);
}

#endif /* PRACTICE_ROM */
