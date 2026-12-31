#ifndef PRACTICE_ATTEMPTS_H
#define PRACTICE_ATTEMPTS_H

#include "../../../include/types.h"

/* Attempt counter: "successes/attempts" per course and star, this session only. */

extern s32 gAttemptsOn;          /* TIMER > ATTEMPTS, saved in the settings */

void attempts_update(void);      /* per gameplay frame */
void attempts_retry(void);       /* reset / race restart */
void attempts_menu_warp(void);   /* level select; counted once Mario is there */
void attempts_spawned(void);     /* Mario placed by a warp */
void attempts_grab(s32 star, s32 noExit);
void attempts_state_loaded(void);
void attempts_clear(void);
void attempts_render(void);

#endif
