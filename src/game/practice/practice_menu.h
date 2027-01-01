#ifndef PRACTICE_MENU_H
#define PRACTICE_MENU_H
#include "../../../include/types.h"
s32  practice_menu_is_open(void);
s32  practice_menu_repos_active(void);   /* 1 while the HUD reposition editor is open */
extern s32 gAudioMode;      /* CUSTOMIZE->MUSIC: audio mode      (persisted) */
extern s32 gMenuSound;      /* CUSTOMIZE->MENU:  menu nav sounds (persisted) */
extern s32 gMenuPlayback;   /* CUSTOMIZE->MENU:  playback mute   (persisted) */
extern s32 gLevelFullNames;   /* SETTINGS > MENU > FULL NAMES */
void practice_menu_preset_config(s32 which);   /* MODE_STAR or MODE_RTA, no save file change */
void practice_menu_mode_tick(void);        /* every frame */
void practice_menu_challenge_open(void);   /* run mode: CHALLENGE only */
void practice_menu_challenge_close(void);
void practice_menu_random_level(void);
extern s32 gLrAction, gStageCap, gStageRng, gStageSeed, gStageSwim, gDoorReverse, gRunSkin;
void practice_menu_capture_defaults(void);  /* once, before the stored settings load */
void practice_menu_open(void);
void practice_menu_close(void);
void practice_menu_update(void);
void practice_menu_render(void);
void practice_menu_audio_enforce(void);  /* per-frame MUSIC mode / PLAYBACK enforcement */
#endif
