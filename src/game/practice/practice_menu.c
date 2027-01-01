/*
 * Usamune Practice ROM — Main Menu
 *
 * Navigation:
 *   DPAD-Down (outside menu) = open
 *   DPAD-Up/Down = choose a row
 *   DPAD-Left/Right (or C-Left/Right) = change the value, held = faster;
 *                Right also opens a row with an arrow
 *   A = switch / next value / open / run (deleting things asks once more)
 *   B = back / close, L = close
 *   R = switch SETTINGS <-> LEVEL SELECT
 */
#include "config.h"
/* VANILLA-PURE translation-unit gate: under PRACTICE_ROM=0 this whole file
   compiles to nothing so no practice symbol can leak into the pure base. */
#if PRACTICE_ROM
#if PRACTICE_ENABLE_MENU

#include "practice_menu.h"
#include "practice_main.h"   /* practice_request_levelsel_warp / _level_reset */
#include "practice_gfx.h"
#include "../game_init.h"
#include "../level_update.h"
#include "../area.h"
#include "../ingame_menu.h"   /* reset_dialog_render_state */
#include "../../../include/PR/os_cont.h"
#include "../../../include/level_table.h"

#if PRACTICE_ENABLE_LEVEL_RESET
#include "level_reset.h"
#endif
#if PRACTICE_ENABLE_FRAME_COUNTER
#include "frame_counter.h"
#endif
#if PRACTICE_ENABLE_SPEED_DISPLAY
#include "speed_display.h"
#endif
#if PRACTICE_ENABLE_ANGLE_DISPLAY
#include "angle_display.h"
#endif
#if PRACTICE_ENABLE_SAVESTATES
#include "savestates.h"
#endif
#if PRACTICE_ENABLE_HUD_CUSTOM
#include "hud_custom.h"
#endif
#if PRACTICE_ENABLE_MARIO_COLORS
#include "mario_colors.h"
#endif
#if PRACTICE_ENABLE_MISC_COLORS
#include "misc_colors.h"
#endif
#if PRACTICE_ENABLE_CAP_EMBLEM
#include "cap_emblem.h"
#endif
#if PRACTICE_ENABLE_DUST_DISPLAY
#include "dust_display.h"
#endif
#if PRACTICE_ENABLE_INPUT_DISPLAY
#include "input_display.h"
#endif
#include "savefile_edit.h"
#include "challenge.h"
#if PRACTICE_ENABLE_VALUES
#include "values.h"
#endif
#if PRACTICE_ENABLE_HUD_REPOSITION
#include "hud_reposition.h"
#endif
#if PRACTICE_ENABLE_SOUND_MUTE
#include "sound_mute.h"
#endif
#if PRACTICE_ENABLE_SETTINGS
#include "practice_settings.h"
#endif
#if PRACTICE_ENABLE_TIMER
#include "timer.h"
#include "attempts.h"
#endif
#if PRACTICE_ENABLE_GHOSTS
#include "ghost.h"
#include "sc64_sd.h"
#include "ghost_fs.h"
#include "ghost_mbx.h"
#include "ghost_online.h"
#endif
#include "../../audio/external.h"   /* play_sound, gGlobalSoundSource */
#include "../../audio/internal.h"   /* struct SequencePlayer (hard volume zero) */
#include "../../audio/load.h"       /* gSequencePlayers[] */
#include "../../../include/sounds.h"

/* Frames remaining to show the "APPLIED!" footer message after an A-apply. */
static s32 sApplyMsgTimer = 0;
static const char *sApplyMsg = "APPLIED";

/* when a direct-apply onChange (e.g. a SAVEFILE selector) actually wrote
   the save, gSfApplied is set — give the same jingle + footer feedback the old
   A-apply path did. */
static void sf_applied_feedback(void) {
    if (gSfApplied) {
        play_sound(SOUND_MENU_MARIO_CASTLE_WARP2, gGlobalSoundSource);
        sApplyMsg = "APPLIED";
        sApplyMsgTimer = 60;   /* ~2s @30fps */
        gSfApplied = 0;
    }
}

/* ---------------------------------------------------------------------------
   Screen layout
   --------------------------------------------------------------------------- */
#define MX_LEFT    14
#define MX_RIGHT  306
#define MY_TOP    208
#define MY_SEP1  (MY_TOP - 20)
#define MY_HEAD  (MY_TOP - 20)  /* page header sits directly under the title */
#define MY_SEP2  (MY_TOP - 38)
#define MY_ITEMS (MY_TOP - 50)  /* first item row */
/* MARIO 64 font is taller -> 1.5x row pitch + fewer rows per page (the rest
   scrolls). Every other style keeps the compact vanilla layout. The macros
   resolve to these accessors so all ~20 call sites pick it up automatically. */
#define MY_STEP_BASE   18
#define ROWS_VIS_BASE  8
static s32 menu_step(void) {
    return (gPgfxStyle == PGFX_STYLE_SM64) ? 27 : MY_STEP_BASE;
}
static s32 menu_rows_vis(void) {
    return (gPgfxStyle == PGFX_STYLE_SM64) ? 5 : ROWS_VIS_BASE;
}
#define MY_STEP   menu_step()
#define ROWS_VIS  menu_rows_vis()

/* ---------------------------------------------------------------------------
   Pages
   --------------------------------------------------------------------------- */
#define PAGE_CATEGORIES    0
#define PAGE_SUBMENU       1
#define PAGE_LEVELSEL      2
#define PAGE_MARIO         4   /* CUSTOMIZE -> MARIO COLORS */
#define PAGE_MUSIC         5   /* CUSTOMIZE -> MUSIC */
#define PAGE_MENUCFG       6   /* CUSTOMIZE -> MENU */
#define PAGE_VALUES_CUSTOM 7   /* VALUES -> custom slot byte editor */
#define PAGE_HUD_EDIT      8   /* HUD -> reposition editor (cursor drag&drop) */
#define PAGE_MUTE_SOUNDS   9   /* MUTE -> per-sound toggle list */
#define PAGE_LEVELSEL_OTH 10   /* LEVEL SELECT -> OTHER sub-area warps */
/* (PAGE_MUTE 11 retired — MUTE rows live in PAGE_MUSIC) */
/* (PAGE_DEFINE 12 retired — the rows live in PRACTICE) */
#define PAGE_INPUT        13   /* HUD -> INPUTS (input display / stick values)*/
#define PAGE_STARCOL      15   /* MISC -> STARS color page */
#define PAGE_COINS        16   /* MISC -> COINS type select */
#define PAGE_COIN_Y       17   /* COINS -> YELLOW COIN color page */
#define PAGE_COIN_B       18   /* COINS -> BLUE COIN color page */
#define PAGE_COIN_R       19   /* COINS -> RED COIN color page */
#define PAGE_HUD_OTHER    20   /* HUD -> OTHER (vanilla HUD show toggles) */
#define PAGE_HUD_COLOR    21   /* CUSTOMIZE > HUD > FONT (Textfarbe) */
#define PAGE_CUST_HUD     22   /* CUSTOMIZE > HUD (FONT / INPUT DISPLAY) */
#define PAGE_ID_COLOR     23   /* CUSTOMIZE > HUD > INPUT DISPLAY colors */
#define PAGE_EMBLEM       24   /* CUSTOMIZE > MARIO > ALPHA (cap letter) */
#define PAGE_MISC_TIMER   25   /* TIMER > MISC TIMER (per-action event flash) */
#define PAGE_GHOST_MISCT  26   /* GHOSTS > GHOST HUD > GMISCT (ghost events) */
#define PAGE_PETS         28   /* CUSTOMIZE > PETS AND ITEMS */
#define PAGE_VALUES       29   /* HUD > MARIO VALUES */
#define PAGE_PRESETS      30   /* SETTINGS > PRESETS */
#define PAGE_CHALLENGE    31   /* the run-start picker; also a main menu tab */
#define PAGE_GHOST_BROWSE 27   /* GHOSTS > LOAD GHOST: SD ghost-file browser */

static s32 sPage           = PAGE_CATEGORIES;
static s32 sOpen           = 0;
static s32 sCatCursor      = 0;
static s32 sCatScroll      = 0;   /* first visible category row */
static s32 sActiveCategory = 0;

/* ---------------------------------------------------------------------------
   SubItem system
   --------------------------------------------------------------------------- */
#define STYPE_TOGGLE  0   /* A or C-R toggles *var 0/1 */
#define STYPE_CYCLE   1   /* A or C-R cycles 0..cycleMax-1, C-L reverses */
#define STYPE_INT     2   /* C-R +step, C-L -step, clamped [imin..imax] */
#define STYPE_ACTION  3   /* A calls action */
#define STYPE_LABEL   4   /* display only */
#define STYPE_HEADER  6   /* group title inside a list, the cursor skips it */

typedef struct {
    const char       *name;
    s32               stype;
    s32              *var;
    s32               imin;
    s32               imax;
    s32               cycleMax;
    const char *const*cycleLabels;
    void            (*action)(void);
    s32              *showWhen;  /* NULL = always visible */
    s32               indent;   /* 0=normal, 1=child (indented) */
    void            (*onChange)(void); /* called after a toggle/cycle/int change */
    s32               enterPage; /* >0: pressing A enters this nested page. If var
                                    is set it only enters when *var == enterVal
                                    (else A cycles); if var is NULL it always
                                    enters (used by CUSTOMIZE -> MARIO/MUSIC/MENU).
                                    0 = no sub-page. Trailing field, so existing
                                    initializers zero-fill it. */
    s32               enterVal;
} SubItem;

/* Visible item list rebuilt each frame */
#define MAX_VIS 48
static const SubItem *sVisList[MAX_VIS];
static s32 sVisCount    = 0;
static s32 sSubCursor   = 0;
static s32 sSubScrollOff= 0;
static const SubItem *sConfirm = NULL;   /* the action that waits for a second A */

/* The way back out of nested pages: every enter pushes, B pops. */
#define NAV_DEPTH 4
static struct { s32 page, cursor, scroll; } sNavStack[NAV_DEPTH];
static s32 sNavDepth = 0;

/* Hold-repeat state for INT items */
static s32 sHoldDir     = 0;  /* -1, 0, +1 */
static s32 sHoldFrames  = 0;
#define HOLD_DELAY  20   /* frames before repeat starts */
#define HOLD_REPEAT  4   /* frames between repeats */

/* DPAD navigation hold-repeat: a tap moves one step; holding a direction for
   ~0.3s then auto-repeats. Without this the menu only single-stepped on tap. */
#define NAV_DELAY   9    /* frames @30fps before auto-repeat starts (~0.3s) */
#define NAV_REPEAT  3    /* frames between repeats while held */
static u16 sNavActive = 0;   /* dpad bit currently held for repeat (0 = none) */
static s32 sNavFrames = 0;
static s32 sNavStepU = 0;
static s32 sNavStepD = 0;
static s32 sNavStepL = 0;
static s32 sNavStepR = 0;

static const char *const sDispModeLabels[]   = { "ALWAYS", "XCAM", "GRAB", "GRABX" };

/* MISC TIMER sub-page: ALL bulk toggle + every per-action toggle */
static void misc_all_changed(void) { timer_misc_all(gMiscAllUi); }
static const SubItem sMiscTimerItems[] = {
    { "ALL",          STYPE_TOGGLE, &gMiscAllUi,           0,0, 0, NULL, NULL, NULL, 0, misc_all_changed },
    { "MOVES", STYPE_HEADER },
    { "  DIVE",         STYPE_TOGGLE, &gMiscAct[MA_DIVE],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  ROLLOUT",      STYPE_TOGGLE, &gMiscAct[MA_ROLLOUT],     0,0, 0, NULL, NULL, NULL, 1 },
    { "  DOUBLE JUMP",  STYPE_TOGGLE, &gMiscAct[MA_DOUBLEJUMP],  0,0, 0, NULL, NULL, NULL, 1 },
    { "  TRIPLE JUMP",  STYPE_TOGGLE, &gMiscAct[MA_TRIPLEJUMP],  0,0, 0, NULL, NULL, NULL, 1 },
    { "  LONG JUMP",    STYPE_TOGGLE, &gMiscAct[MA_LONGJUMP],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  WALL KICK",    STYPE_TOGGLE, &gMiscAct[MA_WALLKICK],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  LEDGE GRAB",   STYPE_TOGGLE, &gMiscAct[MA_LEDGEGRAB],   0,0, 0, NULL, NULL, NULL, 1 },
    { "  GROUND POUND", STYPE_TOGGLE, &gMiscAct[MA_GROUNDPOUND], 0,0, 0, NULL, NULL, NULL, 1 },
    { "  KICK",         STYPE_TOGGLE, &gMiscAct[MA_KICK],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  SLIDE KICK",    STYPE_TOGGLE, &gMiscAct[MA_SLIDEKICK], 0,0, 0, NULL, NULL, NULL, 1 },
    { "  BREAKDANCE",   STYPE_TOGGLE, &gMiscAct[MA_BREAKDANCE],  0,0, 0, NULL, NULL, NULL, 1 },
    { "  CLIP",         STYPE_TOGGLE, &gMiscAct[MA_CLIP],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  WATER ENTER",  STYPE_TOGGLE, &gMiscAct[MA_WATER],       0,0, 0, NULL, NULL, NULL, 1 },
    { "  WATER REG",    STYPE_TOGGLE, &gMiscAct[MA_WATERREG],    0,0, 0, NULL, NULL, NULL, 1 },
    { "OBJECTS", STYPE_HEADER },
    { "  GRAB",         STYPE_TOGGLE, &gMiscAct[MA_GRAB],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  POLE GRAB",    STYPE_TOGGLE, &gMiscAct[MA_POLEGRAB],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  TREE GRAB",    STYPE_TOGGLE, &gMiscAct[MA_TREEGRAB],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  DOOR",         STYPE_TOGGLE, &gMiscAct[MA_DOOR],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  ELEVATOR",     STYPE_TOGGLE, &gMiscAct[MA_ELEVATOR],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  BOX",          STYPE_TOGGLE, &gMiscAct[MA_BOX],         0,0, 0, NULL, NULL, NULL, 1 },
    { "  RIDE",          STYPE_TOGGLE, &gMiscAct[MA_RIDE], 0,0, 0, NULL, NULL, NULL, 1 },
    { "  1UP",           STYPE_TOGGLE, &gMiscAct[MA_1UP], 0,0, 0, NULL, NULL, NULL, 1 },
    { "  CAP SWITCH",   STYPE_TOGGLE, &gMiscAct[MA_CAPSWITCH],   0,0, 0, NULL, NULL, NULL, 1 },
    { "  PURPLE SWITCH",STYPE_TOGGLE, &gMiscAct[MA_PURPLESWITCH],0,0, 0, NULL, NULL, NULL, 1 },
    { "  BCOIN SWITCH", STYPE_TOGGLE, &gMiscAct[MA_BCOINSW],     0,0, 0, NULL, NULL, NULL, 1 },
    { "  SECRET",       STYPE_TOGGLE, &gMiscAct[MA_SECRET],      0,0, 0, NULL, NULL, NULL, 1 },
    { "  COIN",         STYPE_TOGGLE, &gMiscAct[MA_COIN],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  RED COIN",     STYPE_TOGGLE, &gMiscAct[MA_REDCOIN],     0,0, 0, NULL, NULL, NULL, 1 },
    { "  BLUE COIN",    STYPE_TOGGLE, &gMiscAct[MA_BLUECOIN],    0,0, 0, NULL, NULL, NULL, 1 },
    { "HITS", STYPE_HEADER },
    { "  KILL",         STYPE_TOGGLE, &gMiscAct[MA_KILL],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  GOT HIT",      STYPE_TOGGLE, &gMiscAct[MA_HIT],         0,0, 0, NULL, NULL, NULL, 1 },
    { "  BURN",         STYPE_TOGGLE, &gMiscAct[MA_BURN],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  BOWSER GRAB",  STYPE_TOGGLE, &gMiscAct[MA_BOWSERGRAB],  0,0, 0, NULL, NULL, NULL, 1 },
    { "  BOWSER HIT",   STYPE_TOGGLE, &gMiscAct[MA_BOWSERHIT],   0,0, 0, NULL, NULL, NULL, 1 }
};
#define N_MISCTIMER_ITEMS (s32)(sizeof(sMiscTimerItems)/sizeof(sMiscTimerItems[0]))

static void attempts_reset_action(void) {
    attempts_clear();
    gSfApplied = 1;              /* jingle + "APPLIED!" */
}

static const SubItem sTimerItems[] = {
    { "TIMER",         STYPE_TOGGLE, &gTimerEnabled,     0,0, 0, NULL,            NULL, NULL,          0 },
    { "  DISPLAY",     STYPE_CYCLE,  &gTimerDisplayMode, 0,0, 4, sDispModeLabels, NULL, &gTimerEnabled, 1 },
    { "  FADE TIMER",  STYPE_TOGGLE, &gFadeTimerOn,      0,0, 0, NULL,            NULL, &gTimerEnabled, 1 },
    { "  SECTION",     STYPE_TOGGLE, &gSectionTimerOn,   0,0, 0, NULL,            NULL, &gTimerEnabled, 1 },
    { "  REALTIMER",   STYPE_TOGGLE, &gRealtimerOn,      0,0, 0, NULL,            NULL, &gTimerEnabled, 1 },
    { "  RTA TIMER",   STYPE_TOGGLE, &gRtaTimerOn,       0,0, 0, NULL,            NULL, NULL,          1 },
    { "  MISC TIMER",  STYPE_LABEL,  NULL,               0,0, 0, NULL,            NULL, &gTimerEnabled, 1, NULL, PAGE_MISC_TIMER, 0 }
};
#define N_TIMER_ITEMS (s32)(sizeof(sTimerItems)/sizeof(sTimerItems[0]))

/* ---------------------------------------------------------------------------
   HUD submenu (also houses the former VALUES tab entries)
   --------------------------------------------------------------------------- */
#if PRACTICE_ENABLE_VALUES
static const char *const sValSlotLabels[] = { "OFF", "STARS", "LIVES" };
#endif
#if PRACTICE_ENABLE_HUD_CUSTOM
/* HUD -> OTHER nested page: the vanilla-HUD show toggles */
static const SubItem sHudOtherItems[] = {
    { "SHOW LIVES", STYPE_TOGGLE, &gHudShowLives,        0,0, 0, NULL, NULL, NULL, 0 },
    { "SHOW COINS", STYPE_TOGGLE, &gHudShowCoins,        0,0, 0, NULL, NULL, NULL, 0 },
    { "SHOW STARS", STYPE_TOGGLE, &gHudShowStars,        0,0, 0, NULL, NULL, NULL, 0 },
    { "SHOW POWER", STYPE_TOGGLE, &gHudShowPower,        0,0, 0, NULL, NULL, NULL, 0 }
};
#define N_HUD_OTHER_ITEMS (s32)(sizeof(sHudOtherItems)/sizeof(sHudOtherItems[0]))

static const char *const sMColPresetLabels[] = {
    "NORMAL", "YELLOW", "PURPLE", "GREEN", "BLUE", "LIGHT BLUE",
    "RED", "PINK", "WHITE", "BLACK", "ORANGE", "CUSTOM"
};
static const char *const sFontStyleLabels[] = { "CLEAN", "MODERN", "MARIO 64" };
static const SubItem sHudColorItems[] = {
    { "FONT",   STYPE_CYCLE, &gPgfxFontStyle, 0,0, 3, sFontStyleLabels, NULL, NULL, 0, pgfx_font_style_changed },
    { "HUD",    STYPE_CYCLE, &gPgfxHudStyle,  0,0, 3, sFontStyleLabels, NULL, NULL, 0, pgfx_hud_style_changed },
    { "PRESET", STYPE_CYCLE, &gHudColPreset, 0,0, 12 /*MCOL_COUNT*/, sMColPresetLabels, NULL, NULL, 0, pgfx_hudcol_preset_changed },
    { "  R",    STYPE_INT,   &gHudColR, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_hudcol_rgb_changed },
    { "  G",    STYPE_INT,   &gHudColG, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_hudcol_rgb_changed },
    { "  B",    STYPE_INT,   &gHudColB, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_hudcol_rgb_changed }
};
#define N_HUDCOLOR_ITEMS (s32)(sizeof(sHudColorItems)/sizeof(sHudColorItems[0]))

/* HUD > STYLE */
static const SubItem sCustHudItems[] = {
    { "OUTLINE",       STYPE_TOGGLE, &gPgfxOutline, 0,0,0, NULL, NULL, NULL, 0 },
    { "FONT",          STYPE_LABEL, NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_HUD_COLOR, 0 },
    { "INPUT DISPLAY", STYPE_LABEL, NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_ID_COLOR,  0 }
};
#define N_CUSTHUD_ITEMS (s32)(sizeof(sCustHudItems)/sizeof(sCustHudItems[0]))

/* CUSTOMIZE > HUD > INPUT DISPLAY — 4 unabhaengige Farbgruppen */
static const SubItem sIdColorItems[] = {
    { "STICK RING",  STYPE_CYCLE, &gIdRingPreset, 0,0, 12, sMColPresetLabels, NULL, NULL, 0, pgfx_idring_preset_changed },
    { "  R", STYPE_INT, &gIdRingR, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idring_rgb_changed },
    { "  G", STYPE_INT, &gIdRingG, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idring_rgb_changed },
    { "  B", STYPE_INT, &gIdRingB, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idring_rgb_changed },
    { "STICK CAP",   STYPE_CYCLE, &gIdCapPreset, 0,0, 12, sMColPresetLabels, NULL, NULL, 0, pgfx_idcap_preset_changed },
    { "  R", STYPE_INT, &gIdCapR, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idcap_rgb_changed },
    { "  G", STYPE_INT, &gIdCapG, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idcap_rgb_changed },
    { "  B", STYPE_INT, &gIdCapB, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idcap_rgb_changed },
    { "BUTTONS",     STYPE_CYCLE, &gIdBtnPreset, 0,0, 12, sMColPresetLabels, NULL, NULL, 0, pgfx_idbtn_preset_changed },
    { "  R", STYPE_INT, &gIdBtnR, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idbtn_rgb_changed },
    { "  G", STYPE_INT, &gIdBtnG, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idbtn_rgb_changed },
    { "  B", STYPE_INT, &gIdBtnB, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idbtn_rgb_changed },
    { "BUTTON FONT", STYPE_CYCLE, &gIdBFntPreset, 0,0, 12, sMColPresetLabels, NULL, NULL, 0, pgfx_idbfnt_preset_changed },
    { "  R", STYPE_INT, &gIdBFntR, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idbfnt_rgb_changed },
    { "  G", STYPE_INT, &gIdBFntG, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idbfnt_rgb_changed },
    { "  B", STYPE_INT, &gIdBFntB, 0, 255, 0, NULL, NULL, NULL, 1, pgfx_idbfnt_rgb_changed }
};
#define N_IDCOLOR_ITEMS (s32)(sizeof(sIdColorItems)/sizeof(sIdColorItems[0]))

#if PRACTICE_ENABLE_VALUES
static const SubItem sValuesItems[] = {
    { "FSPEED",     STYPE_CYCLE,  &gValFSpeedSel,  0,0, 3, sValSlotLabels, NULL, NULL, 0, values_sel_fspeed },
    { "VSPEED",     STYPE_CYCLE,  &gValVSpeedSel,  0,0, 3, sValSlotLabels, NULL, NULL, 0, values_sel_vspeed },
    { "ANGLE",      STYPE_TOGGLE, &gValAngleOn,    0,0, 0, NULL,           NULL, NULL, 0 },
    { "POS XYZ",    STYPE_TOGGLE, &gValPosOn,      0,0, 0, NULL,           NULL, NULL, 0 },
    { "WK DISPLAY", STYPE_TOGGLE, &gValWkOn,       0,0, 0, NULL,           NULL, NULL, 0 },
    { "DUST",       STYPE_TOGGLE, &gValDustOn,     0,0, 0, NULL,           NULL, NULL, 0 }
};
#define N_VALUES_ITEMS (s32)(sizeof(sValuesItems)/sizeof(sValuesItems[0]))
#endif

static const SubItem sHudItems[] = {
#if PRACTICE_ENABLE_INPUT_DISPLAY
    { "INPUTS",       STYPE_LABEL,  NULL,          0,0, 0, NULL, NULL, NULL, 0, NULL, PAGE_INPUT, 0 },
#endif
#if PRACTICE_ENABLE_VALUES
    { "MARIO VALUES", STYPE_LABEL,  NULL,          0,0, 0, NULL, NULL, NULL, 0, NULL, PAGE_VALUES, 0 },
    { "LAG FRAMES",   STYPE_CYCLE,  &gValLagSel,   0,0, 3, sValSlotLabels, NULL, NULL, 0, values_sel_lag },
    { "FPS",          STYPE_TOGGLE, &gValFpsOn,    0,0, 0, NULL, NULL, NULL, 0 },
#endif
    { "ATTEMPTS",     STYPE_TOGGLE, &gAttemptsOn,  0,0, 0, NULL, NULL, NULL, 0 },
    { "  CLEAR COUNT",STYPE_ACTION, NULL,          0,0, 0, NULL, attempts_reset_action, &gAttemptsOn, 1 },
    { "GAME HUD",     STYPE_LABEL,  NULL,          0,0, 0, NULL, NULL, NULL, 0, NULL, PAGE_HUD_OTHER, 0 },
#if PRACTICE_ENABLE_VALUES
    { "MEMORY",       STYPE_TOGGLE, &gValCustomOn, 0,0, 0, NULL, NULL, NULL, 0 },
    { "  SLOT 1",     STYPE_LABEL,  NULL, 0,0, 0, NULL, NULL, &gValCustomOn, 1, NULL, PAGE_VALUES_CUSTOM, 0 },
    { "  SLOT 2",     STYPE_LABEL,  NULL, 0,0, 0, NULL, NULL, &gValCustomOn, 1, NULL, PAGE_VALUES_CUSTOM, 1 },
    { "  SLOT 3",     STYPE_LABEL,  NULL, 0,0, 0, NULL, NULL, &gValCustomOn, 1, NULL, PAGE_VALUES_CUSTOM, 2 },
    { "  SLOT 4",     STYPE_LABEL,  NULL, 0,0, 0, NULL, NULL, &gValCustomOn, 1, NULL, PAGE_VALUES_CUSTOM, 3 },
    { "  SLOT 5",     STYPE_LABEL,  NULL, 0,0, 0, NULL, NULL, &gValCustomOn, 1, NULL, PAGE_VALUES_CUSTOM, 4 },
#endif
    { "STYLE",        STYPE_LABEL,  NULL,          0,0, 0, NULL, NULL, NULL, 0, NULL, PAGE_CUST_HUD, 0 },
#if PRACTICE_ENABLE_HUD_REPOSITION
    { "REPOSITION",   STYPE_LABEL,  NULL,          0,0, 0, NULL, NULL, NULL, 0, NULL, PAGE_HUD_EDIT, 0 }
#endif
};
#define N_HUD_ITEMS (s32)(sizeof(sHudItems)/sizeof(sHudItems[0]))
#else
static const SubItem sHudItems[] = {
    { "DISABLED", STYPE_LABEL, NULL, 0,0, 0, NULL, NULL, NULL, 0 }
};
#define N_HUD_ITEMS 1
#endif

/* MARIO page extras (saved in practice_settings.c). */
s32 gPracticeHoldItem = 0;    /* what Mario carries (looks only), see sHoldLabels */
s32 gPracticeFollower = 0;    /* who walks behind Mario (looks only) */
s32 gPracticeUkikiCap = 0;    /* a held or following pet wears the cap */
s32 gPracticeKeepCap = 0;     /* ... and Mario keeps his own on */
s32 gPracticeStarJump  = 0;   /* 120-star triple jump without 120 stars */

/* Switching it off takes the jump away again right away. */
static void star_jump_changed(void) {
    extern u8 gSpecialTripleJump;
    if (!gPracticeStarJump) gSpecialTripleJump = FALSE;
}

/* ---------------------------------------------------------------------------
   MARIO color submenu
   --------------------------------------------------------------------------- */
#if PRACTICE_ENABLE_MARIO_COLORS
/* PRESET loads a full character palette; touching any toggle/RGB afterwards
   flips the label back to CUSTOM. Z (hold) on this page = back to vanilla. */
static const char *const sMarioPresetLabels[] = {
    "CUSTOM", "LUIGI", "WARIO", "WALUIGI", "BLACK", "WHITE",
    "YELLOW", "PURPLE", "GREEN", "BLUE", "LIGHT BLUE", "RED", "PINK", "ORANGE"
};
/* PETS AND ITEMS shows the one gPracticeHoldItem value as two rows, things and pets */
static s32 sItemSel, sCarrySel;
static const char *const sItemLabels[] = { "OFF", "CAP", "2 CAPS", "STAR", "1UP", "KEY", "RED COIN" };
static const char *const sCarryLabels[] = { "OFF", "PENGUIN", "UKIKI", "MIPS", "BOO", "MOLE", "BAT", "OWL" };
static void item_changed(void)  { gPracticeHoldItem = sItemSel; }
static void carry_changed(void) { gPracticeHoldItem = sCarrySel ? sCarrySel + 6 : 0; }
static const SubItem sMarioItems[] = {
    { "PRESET",    STYPE_CYCLE,  &gMarioPreset, 0,0, MARIO_PRESET_COUNT, sMarioPresetLabels, NULL, NULL, 0, mario_colors_set_preset },
#if PRACTICE_ENABLE_CAP_EMBLEM
    /* cap-emblem letter submenu (change the M into A-Z / 0-9 + color) */
    { "ALPHA",     STYPE_LABEL,  NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_EMBLEM, 0 },
#endif
    /* CAP + SHIRT + ARMS */
    { "CAP+SHIRT", STYPE_TOGGLE, &gMarioCapEnabled, 0,0, 0, NULL, NULL, NULL,              0, mario_colors_touch },
    { "  R",       STYPE_INT,    &gMarioCapR,        0, 255, 0, NULL, NULL, &gMarioCapEnabled, 1, mario_colors_touch },
    { "  G",       STYPE_INT,    &gMarioCapG,        0, 255, 0, NULL, NULL, &gMarioCapEnabled, 1, mario_colors_touch },
    { "  B",       STYPE_INT,    &gMarioCapB,        0, 255, 0, NULL, NULL, &gMarioCapEnabled, 1, mario_colors_touch },
    { "  SHADOW",  STYPE_INT,    &gMarioShadow[0],   0, 100, 0, NULL, NULL, &gMarioCapEnabled, 1, mario_colors_touch },
    /* OVERALLS + THIGHS */
    { "OVERALLS",  STYPE_TOGGLE, &gMarioOvlEnabled, 0,0, 0, NULL, NULL, NULL,              0, mario_colors_touch },
    { "  R",       STYPE_INT,    &gMarioOvlR,        0, 255, 0, NULL, NULL, &gMarioOvlEnabled, 1, mario_colors_touch },
    { "  G",       STYPE_INT,    &gMarioOvlG,        0, 255, 0, NULL, NULL, &gMarioOvlEnabled, 1, mario_colors_touch },
    { "  B",       STYPE_INT,    &gMarioOvlB,        0, 255, 0, NULL, NULL, &gMarioOvlEnabled, 1, mario_colors_touch },
    { "  SHADOW",  STYPE_INT,    &gMarioShadow[1],   0, 100, 0, NULL, NULL, &gMarioOvlEnabled, 1, mario_colors_touch },
    /* GLOVES + HANDS + WINGS */
    { "GLOVES",    STYPE_TOGGLE, &gMarioGlvEnabled, 0,0, 0, NULL, NULL, NULL,              0, mario_colors_touch },
    { "  R",       STYPE_INT,    &gMarioGlvR,        0, 255, 0, NULL, NULL, &gMarioGlvEnabled, 1, mario_colors_touch },
    { "  G",       STYPE_INT,    &gMarioGlvG,        0, 255, 0, NULL, NULL, &gMarioGlvEnabled, 1, mario_colors_touch },
    { "  B",       STYPE_INT,    &gMarioGlvB,        0, 255, 0, NULL, NULL, &gMarioGlvEnabled, 1, mario_colors_touch },
    { "  SHADOW",  STYPE_INT,    &gMarioShadow[2],   0, 100, 0, NULL, NULL, &gMarioGlvEnabled, 1, mario_colors_touch },
    /* BOOTS / FEET */
    { "BOOTS",     STYPE_TOGGLE, &gMarioBotEnabled, 0,0, 0, NULL, NULL, NULL,              0, mario_colors_touch },
    { "  R",       STYPE_INT,    &gMarioBotR,        0, 255, 0, NULL, NULL, &gMarioBotEnabled, 1, mario_colors_touch },
    { "  G",       STYPE_INT,    &gMarioBotG,        0, 255, 0, NULL, NULL, &gMarioBotEnabled, 1, mario_colors_touch },
    { "  B",       STYPE_INT,    &gMarioBotB,        0, 255, 0, NULL, NULL, &gMarioBotEnabled, 1, mario_colors_touch },
    { "  SHADOW",  STYPE_INT,    &gMarioShadow[3],   0, 100, 0, NULL, NULL, &gMarioBotEnabled, 1, mario_colors_touch },
    /* SKIN / FACE */
    { "SKIN",      STYPE_TOGGLE, &gMarioSknEnabled, 0,0, 0, NULL, NULL, NULL,              0, mario_colors_touch },
    { "  R",       STYPE_INT,    &gMarioSknR,        0, 255, 0, NULL, NULL, &gMarioSknEnabled, 1, mario_colors_touch },
    { "  G",       STYPE_INT,    &gMarioSknG,        0, 255, 0, NULL, NULL, &gMarioSknEnabled, 1, mario_colors_touch },
    { "  B",       STYPE_INT,    &gMarioSknB,        0, 255, 0, NULL, NULL, &gMarioSknEnabled, 1, mario_colors_touch },
    { "  SHADOW",  STYPE_INT,    &gMarioShadow[4],   0, 100, 0, NULL, NULL, &gMarioSknEnabled, 1, mario_colors_touch },
    /* HAIR + MUSTACHE */
    { "HAIR",      STYPE_TOGGLE, &gMarioHarEnabled, 0,0, 0, NULL, NULL, NULL,              0, mario_colors_touch },
    { "  R",       STYPE_INT,    &gMarioHarR,        0, 255, 0, NULL, NULL, &gMarioHarEnabled, 1, mario_colors_touch },
    { "  G",       STYPE_INT,    &gMarioHarG,        0, 255, 0, NULL, NULL, &gMarioHarEnabled, 1, mario_colors_touch },
    { "  B",       STYPE_INT,    &gMarioHarB,        0, 255, 0, NULL, NULL, &gMarioHarEnabled, 1, mario_colors_touch },
    { "  SHADOW",  STYPE_INT,    &gMarioShadow[5],   0, 100, 0, NULL, NULL, &gMarioHarEnabled, 1, mario_colors_touch }
};
#define N_MARIO_ITEMS (s32)(sizeof(sMarioItems)/sizeof(sMarioItems[0]))
#else
static const SubItem sMarioItems[] = {
    { "DISABLED", STYPE_LABEL, NULL, 0,0, 0, NULL, NULL, NULL, 0 }
};
#define N_MARIO_ITEMS 1
#endif

/* ---------------------------------------------------------------------------
   CUSTOMIZE category — houses MARIO COLORS + MUSIC + MENU sub-pages.
   --------------------------------------------------------------------------- */
/* Audio mode (applied event-driven by menu_audio_apply). */
#define AUDIO_MUSIC_SFX  0
#define AUDIO_SFX_ONLY   1
#define AUDIO_MUSIC_ONLY 2
#define AUDIO_NONE       3
s32 gAudioMode   = AUDIO_MUSIC_SFX;
s32 gMenuSound   = 1;   /* play menu navigation / open-close sounds */
s32 gMenuPlayback = 1;  /* OFF = mute all game audio while the menu is up */

/* The MUSIC mode + PLAYBACK are enforced every frame by practice_menu_audio_enforce
   (no onChange needed — the next frame picks up the change). */
static const char *const sAudioModeLabels[] = { "MUSIC+SFX", "SFX ONLY", "MUSIC ONLY", "NONE" };
static const SubItem sMusicItems[] = {
    { "AUDIO", STYPE_CYCLE, &gAudioMode, 0,0, 4, sAudioModeLabels, NULL, NULL, 0, NULL }
#if PRACTICE_ENABLE_SOUND_MUTE
    /* former CUSTOMIZE > MUTE page, folded in here */
    ,{ "CUSTOM MUTE", STYPE_TOGGLE, &gMuteEnabled, 0,0, 0, NULL, NULL, NULL,          0 }
    ,{ "  SOUNDS",    STYPE_LABEL,  NULL,          0,0, 0, NULL, NULL, &gMuteEnabled, 1, NULL, PAGE_MUTE_SOUNDS, 0 }
#endif
};
#define N_MUSIC_ITEMS (s32)(sizeof(sMusicItems)/sizeof(sMusicItems[0]))

s32 gLevelFullNames = 0;
static const SubItem sMenuCfgItems[] = {
    { "FULL NAMES", STYPE_TOGGLE, &gLevelFullNames, 0,0, 0, NULL, NULL, NULL, 0, NULL },
    { "MENU SOUND", STYPE_TOGGLE, &gMenuSound,    0,0, 0, NULL, NULL, NULL, 0, NULL },
    { "PLAYBACK",   STYPE_TOGGLE, &gMenuPlayback, 0,0, 0, NULL, NULL, NULL, 0, NULL }
};
#define N_MENUCFG_ITEMS (s32)(sizeof(sMenuCfgItems)/sizeof(sMenuCfgItems[0]))

#if PRACTICE_ENABLE_MISC_COLORS
/* ---------------------------------------------------------------------------
   CUSTOMIZE > MISC — custom STAR and COIN colors.
   Each color page = PRESET cycle + R/G/B INT items. Picking a color preset
   copies its RGB into the items (misc_colors.c); editing R/G/B flips the
   preset to CUSTOM. Z (hold) on a page resets it to vanilla.
   --------------------------------------------------------------------------- */
static const SubItem sStarColItems[] = {
    { "PRESET", STYPE_CYCLE, &gStarColPreset, 0,0, MCOL_COUNT, sMColPresetLabels, NULL, NULL, 0, misc_colors_star_preset_changed },
    { "  R",    STYPE_INT,   &gStarColR, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_star_rgb_changed },
    { "  G",    STYPE_INT,   &gStarColG, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_star_rgb_changed },
    { "  B",    STYPE_INT,   &gStarColB, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_star_rgb_changed }
};
#define N_STARCOL_ITEMS (s32)(sizeof(sStarColItems)/sizeof(sStarColItems[0]))

static const SubItem sCoinSelItems[] = {
    { "YELLOW COIN", STYPE_LABEL, NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_COIN_Y, 0 },
    { "BLUE COIN",   STYPE_LABEL, NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_COIN_B, 0 },
    { "RED COIN",    STYPE_LABEL, NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_COIN_R, 0 }
};
#define N_COINSEL_ITEMS (s32)(sizeof(sCoinSelItems)/sizeof(sCoinSelItems[0]))

static const SubItem sCoinYItems[] = {
    { "PRESET", STYPE_CYCLE, &gCoinYPreset, 0,0, MCOL_COUNT, sMColPresetLabels, NULL, NULL, 0, misc_colors_coin_y_preset_changed },
    { "  R",    STYPE_INT,   &gCoinYR, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_coin_y_rgb_changed },
    { "  G",    STYPE_INT,   &gCoinYG, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_coin_y_rgb_changed },
    { "  B",    STYPE_INT,   &gCoinYB, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_coin_y_rgb_changed }
};
static const SubItem sCoinBItems[] = {
    { "PRESET", STYPE_CYCLE, &gCoinBPreset, 0,0, MCOL_COUNT, sMColPresetLabels, NULL, NULL, 0, misc_colors_coin_b_preset_changed },
    { "  R",    STYPE_INT,   &gCoinBR, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_coin_b_rgb_changed },
    { "  G",    STYPE_INT,   &gCoinBG, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_coin_b_rgb_changed },
    { "  B",    STYPE_INT,   &gCoinBB, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_coin_b_rgb_changed }
};
static const SubItem sCoinRItems[] = {
    { "PRESET", STYPE_CYCLE, &gCoinRPreset, 0,0, MCOL_COUNT, sMColPresetLabels, NULL, NULL, 0, misc_colors_coin_r_preset_changed },
    { "  R",    STYPE_INT,   &gCoinRR, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_coin_r_rgb_changed },
    { "  G",    STYPE_INT,   &gCoinRG, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_coin_r_rgb_changed },
    { "  B",    STYPE_INT,   &gCoinRB, 0, 255, 0, NULL, NULL, NULL, 1, misc_colors_coin_r_rgb_changed }
};
#define N_COINCOL_ITEMS (s32)(sizeof(sCoinYItems)/sizeof(sCoinYItems[0]))
#endif

#if PRACTICE_ENABLE_CAP_EMBLEM
/* ---------------------------------------------------------------------------
   CUSTOMIZE > MARIO > ALPHA — the cap emblem letter. LETTER cycles OFF (vanilla
   M) / A-Z / 0-9; the color uses the same preset cycle + R/G/B as the coins.
   --------------------------------------------------------------------------- */
static const char *const sCapEmblemLabels[] = {
    "OFF", "A","B","C","D","E","F","G","H","I","J","K","L","M",
    "N","O","P","Q","R","S","T","U","V","W","X","Y","Z",
    "0","1","2","3","4","5","6","7","8","9"
};
static const SubItem sEmblemItems[] = {
    { "ALPHA",  STYPE_CYCLE, &gCapEmblemChar,   0,0, CAP_EMBLEM_NVALUES, sCapEmblemLabels,  NULL, NULL, 0, cap_emblem_char_changed },
    /* letter color */
    { "PRESET", STYPE_CYCLE, &gCapEmblemPreset, 0,0, MCOL_COUNT,         sMColPresetLabels, NULL, NULL, 0, cap_emblem_preset_changed },
    { "  R",    STYPE_INT,   &gCapEmblemR, 0, 255, 0, NULL, NULL, NULL, 1, cap_emblem_rgb_changed },
    { "  G",    STYPE_INT,   &gCapEmblemG, 0, 255, 0, NULL, NULL, NULL, 1, cap_emblem_rgb_changed },
    { "  B",    STYPE_INT,   &gCapEmblemB, 0, 255, 0, NULL, NULL, NULL, 1, cap_emblem_rgb_changed },
    /* background (the disc behind the letter) color */
    { "BASE",   STYPE_CYCLE, &gCapEmblemBasePreset, 0,0, MCOL_COUNT,     sMColPresetLabels, NULL, NULL, 0, cap_emblem_base_preset_changed },
    { "  R",    STYPE_INT,   &gCapEmblemBaseR, 0, 255, 0, NULL, NULL, NULL, 1, cap_emblem_base_rgb_changed },
    { "  G",    STYPE_INT,   &gCapEmblemBaseG, 0, 255, 0, NULL, NULL, NULL, 1, cap_emblem_base_rgb_changed },
    { "  B",    STYPE_INT,   &gCapEmblemBaseB, 0, 255, 0, NULL, NULL, NULL, 1, cap_emblem_base_rgb_changed }
};
#define N_EMBLEM_ITEMS (s32)(sizeof(sEmblemItems)/sizeof(sEmblemItems[0]))
#endif

/* COLORS submenu removed — MARIO/STARS/COINS/HUD now live directly here. */
static const char *const sFollowLabels[] = { "OFF", "PENGUIN", "UKIKI", "MIPS", "BOO", "MOLE", "BAT", "OWL" };
static const char *const sPetCapLabels[] = { "OFF", "HEAD", "BACK" };
static const char *const sPetLetterLabels[] = {
    "SAME", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
static const SubItem sPetItems[] = {
    { "HOLD ITEM",    STYPE_CYCLE,  &sItemSel,   0,0, 7, sItemLabels,  NULL, NULL, 0, item_changed },
    { "PET ON MARIO", STYPE_CYCLE,  &sCarrySel,  0,0, 8, sCarryLabels, NULL, NULL, 0, carry_changed },
    { "FOLLOW PET",   STYPE_CYCLE,  &gPracticeFollower, 0,0, 8, sFollowLabels, NULL, NULL, 0 },
    { "PET CAP",   STYPE_CYCLE,  &gPracticeUkikiCap, 0,0, 3, sPetCapLabels, NULL, NULL, 0 },
    { "  PET LETTER", STYPE_CYCLE, &gPetEmblemChar, 0,0, 37, sPetLetterLabels, NULL, &gPracticeUkikiCap, 1 },
    { "  MARIO CAP TOO", STYPE_TOGGLE, &gPracticeKeepCap, 0,0, 0, NULL,       NULL, &gPracticeUkikiCap, 1 },
};
#define N_PET_ITEMS (s32)(sizeof(sPetItems)/sizeof(sPetItems[0]))

static const SubItem sLooksItems[] = {
#if PRACTICE_ENABLE_MARIO_COLORS
    { "MARIO",          STYPE_LABEL, NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_MARIO,   0 },
#endif
    { "PETS AND ITEMS", STYPE_LABEL, NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_PETS,    0 }
#if PRACTICE_ENABLE_MISC_COLORS
   ,{ "STARS",          STYPE_LABEL, NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_STARCOL, 0 }
   ,{ "COINS",          STYPE_LABEL, NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_COINS,   0 }
#endif
};
#define N_LOOKS_ITEMS (s32)(sizeof(sLooksItems)/sizeof(sLooksItems[0]))

/* ---------------------------------------------------------------------------
   PRACTICE submenu: everything about repeating a try
   --------------------------------------------------------------------------- */
#if PRACTICE_ENABLE_LEVEL_RESET
static const char *const sResetModeLabels[] = { "QUICK", "LAST WARP", "STAR SELECT", "FULL RELOAD" };
#endif
#if PRACTICE_ENABLE_SAVESTATES
static const char *const sLoadMethodLabels[] = { "DPAD-UP", "4x C" };
#endif
static const SubItem sChallengeItems[] = {
    { "NO LONG JUMP",    STYPE_TOGGLE, &gBan[BAN_LJ],       0,0, 0, NULL, NULL, NULL, 0 },
    { "NO DOUBLE JUMP",  STYPE_TOGGLE, &gBan[BAN_DJ],       0,0, 0, NULL, NULL, NULL, 0 },
    { "NO TRIPLE JUMP",  STYPE_TOGGLE, &gBan[BAN_TJ],       0,0, 0, NULL, NULL, NULL, 0 },
    { "NO SIDE FLIP",    STYPE_TOGGLE, &gBan[BAN_SIDEFLIP], 0,0, 0, NULL, NULL, NULL, 0 },
    { "NO BACKFLIP",     STYPE_TOGGLE, &gBan[BAN_BACKFLIP], 0,0, 0, NULL, NULL, NULL, 0 },
    { "NO WALL KICK",    STYPE_TOGGLE, &gBan[BAN_WALLKICK], 0,0, 0, NULL, NULL, NULL, 0 },
    { "NO DIVE",         STYPE_TOGGLE, &gBan[BAN_DIVE],     0,0, 0, NULL, NULL, NULL, 0 },
    { "NO GROUND POUND", STYPE_TOGGLE, &gBan[BAN_POUND],    0,0, 0, NULL, NULL, NULL, 0 },
    { "NO KICK",         STYPE_TOGGLE, &gBan[BAN_KICK],     0,0, 0, NULL, NULL, NULL, 0 }
};
#define N_CHALLENGE_ITEMS (s32)(sizeof(sChallengeItems)/sizeof(sChallengeItems[0]))
/* what the run-start picker offers: the skin, then the moves */
static SubItem sRunItems[1 + sizeof(sChallengeItems)/sizeof(sChallengeItems[0])];
#define N_RUN_ITEMS (1 + N_CHALLENGE_ITEMS)

s32 gLrAction = 0;   /* L + R: 0 off, 1..4 = reset mode + 1, 5 = random level */
static const char *const sLrLabels[] = {
    "OFF", "QUICK", "LAST WARP", "STAR SELECT", "FULL RELOAD", "RANDOM LEVEL"
};
s32 gStageCap = 0;   /* cap Mario starts an attempt with */
s32 gStageRng = 0;   /* every attempt starts from the same random seed */
s32 gStageSeed = 0;
static const char *const sStageCapLabels[] = { "OFF", "WING", "METAL", "VANISH" };
s32 gStageSwim = 0;   /* 0 = off, else strength 150 + 10 * value */
static const char *const sSwimLabels[] = {
    "OFF", "160", "170", "180", "190", "200", "210", "220",
    "230", "240", "250", "260", "270", "280"
};
s32 gDoorReverse = 0;   /* a reset to a door comes out of the other side */
s32 gRunSkin = 1;       /* run mode keeps the Mario colors */

static const SubItem sPracticeItems[] = {
#if PRACTICE_ENABLE_LEVEL_RESET
    { "L RESET",       STYPE_TOGGLE, &gLResetEnabled, 0,0, 0, NULL, NULL, NULL, 0 },
    { "  MODE",        STYPE_CYCLE,  &gResetMode, 0,0, 4, sResetModeLabels, NULL, &gLResetEnabled, 1 },
    { "  L + R",       STYPE_CYCLE,  &gLrAction,  0,0, 6, sLrLabels,        NULL, &gLResetEnabled, 1 },
    { "  REVERSE DOOR",STYPE_TOGGLE, &gDoorReverse,0,0, 0, NULL,            NULL, &gLResetEnabled, 1 },
#endif
#if PRACTICE_ENABLE_SAVESTATES
    { "SAVESTATES",    STYPE_TOGGLE, &gSavestatesEnabled,   0,0, 0, NULL, NULL, NULL, 0 },
    { "  LOAD METHOD", STYPE_CYCLE,  &gSavestateLoadMethod, 0,0, 2, sLoadMethodLabels, NULL, &gSavestatesEnabled, 1 },
#endif
    { "START COINS",   STYPE_TOGGLE, &gDefCoinOn,    0,0,   0, NULL, NULL, NULL,        0 },
    { "  COUNT",       STYPE_INT,    &gDefCoinCount, 0,255, 0, NULL, NULL, &gDefCoinOn, 1 },
    { "START REDS",    STYPE_TOGGLE, &gDefRedOn,     0,0,   0, NULL, NULL, NULL,        0 },
    { "  COUNT",       STYPE_INT,    &gDefRedCount,  1,7,   0, NULL, NULL, &gDefRedOn,  1 },
    { "STAR JUMP",     STYPE_TOGGLE, &gPracticeStarJump, 0,0, 0, NULL, NULL, NULL, 0, star_jump_changed }
};
#define N_PRACTICE_ITEMS (s32)(sizeof(sPracticeItems)/sizeof(sPracticeItems[0]))

/* ---------------------------------------------------------------------------
   GHOSTS submenu — settings only (ON/OFF, save mode, race render, backend,
   G-HUD toggles). The dynamic ghost browser (Level->Star->Ghost) and DATABASE
   page arrive later.
   --------------------------------------------------------------------------- */
#if PRACTICE_ENABLE_GHOSTS
static const char *const sGhostSaveLabels[]    = { "MANUAL", "ALWAYS", "RECORD" };
static const char *const sGhostRenderLabels[]  = { "CONSOLE", "FULL", "CONSOLE++" };
static const char *const sGhostBackendLabels[] = { "N64", "EMU" };
static const char *const sGhostSoundLabels[]   = { "NORMAL", "PITCH", "OFF" };

/* Derived visibility for the GHOST HUD rows: they show only when BOTH the
   master GHOSTS toggle and the GHOST HUD group toggle are on. showWhen takes a
   single flag, so we recompute this combined flag every menu frame in
   build_vis_list. */
static s32 sGhostHudVis = 0;
/* SAVE row visible only when GHOSTS *and* RECORD GHOST are on — otherwise the
   sub-sub item stayed expanded after turning GHOSTS off. Combined like the HUD
   flag above; recomputed each frame in build_vis_list. */
static s32 sGhostSaveVis = 0;
/* Bug#2: TRANSPARENCY row unfolds only when GHOSTS is on AND RACE RENDER == FULL
   (the billboard modes have no alpha). showWhen takes ONE flag and FULL is value 1
   while CONSOLEPP is 2 (both nonzero), so a plain &gGhostRaceRender would wrongly show
   under CONSOLEPP too — recompute the exact-FULL flag each frame in build_vis_list. */
static s32 sGhostFullVis = 0;

/* GMISCT sub-page: ALL bulk toggle + per-action toggles (mirrors MISC TIMER,
   but for the ghost's events shown in the race HUD). Same MA_* action set. */
static void ghost_misc_all_changed(void) {
    s32 i;
    for (i = 0; i < MA_COUNT; i++) gGhostMiscAct[i] = gGhostMiscAll;
}

static void ghost_browse_open(void);   /* open the SD ghost-file browser page
                                          (still reachable via the R-cycle). */

/* RECORD GHOST toggled ON -> auto-set every precondition a ghost run needs, so it
   records out of the box: TXT = NONE (no entry/intro textboxes — they break ghosts),
   TIMER on + XCAM + SECTION on, DEFINE COIN/RED off. (Only when turning ON.) */
static void ghost_record_toggle_changed(void) {
    if (!gGhostRecordOn) return;
    gStageTxt  = STAGE_TXT_NONE;
    gDefCoinOn = 0;
    gDefRedOn  = 0;
#if PRACTICE_ENABLE_TIMER
    gTimerEnabled     = 1;
    gSectionTimerOn   = 1;
    /* Do NOT force the DISPLAY/timing method anymore — respect the user's choice
       (GRAB / XCAM / GRABX / ALWAYS). The ghost captures gTimerDisplayMode as its
       method tag, and the timer measures per that mode, so forcing XCAM here made a
       GRAB/GRABX selection get recorded/measured wrong. */
#endif
}
static const SubItem sGhostMiscItems[] = {
    { "ALL",          STYPE_TOGGLE, &gGhostMiscAll,             0,0, 0, NULL, NULL, NULL, 0, ghost_misc_all_changed },
    { "MOVES", STYPE_HEADER },
    { "  DIVE",         STYPE_TOGGLE, &gGhostMiscAct[MA_DIVE],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  ROLLOUT",      STYPE_TOGGLE, &gGhostMiscAct[MA_ROLLOUT],     0,0, 0, NULL, NULL, NULL, 1 },
    { "  DOUBLE JUMP",  STYPE_TOGGLE, &gGhostMiscAct[MA_DOUBLEJUMP],  0,0, 0, NULL, NULL, NULL, 1 },
    { "  TRIPLE JUMP",  STYPE_TOGGLE, &gGhostMiscAct[MA_TRIPLEJUMP],  0,0, 0, NULL, NULL, NULL, 1 },
    { "  LONG JUMP",    STYPE_TOGGLE, &gGhostMiscAct[MA_LONGJUMP],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  WALL KICK",    STYPE_TOGGLE, &gGhostMiscAct[MA_WALLKICK],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  LEDGE GRAB",   STYPE_TOGGLE, &gGhostMiscAct[MA_LEDGEGRAB],   0,0, 0, NULL, NULL, NULL, 1 },
    { "  GROUND POUND", STYPE_TOGGLE, &gGhostMiscAct[MA_GROUNDPOUND], 0,0, 0, NULL, NULL, NULL, 1 },
    { "  KICK",         STYPE_TOGGLE, &gGhostMiscAct[MA_KICK],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  BREAKDANCE",   STYPE_TOGGLE, &gGhostMiscAct[MA_BREAKDANCE],  0,0, 0, NULL, NULL, NULL, 1 },
    { "  CLIP",         STYPE_TOGGLE, &gGhostMiscAct[MA_CLIP],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  WATER ENTER",  STYPE_TOGGLE, &gGhostMiscAct[MA_WATER],       0,0, 0, NULL, NULL, NULL, 1 },
    { "  WATER REG",    STYPE_TOGGLE, &gGhostMiscAct[MA_WATERREG],    0,0, 0, NULL, NULL, NULL, 1 },
    { "OBJECTS", STYPE_HEADER },
    { "  GRAB",         STYPE_TOGGLE, &gGhostMiscAct[MA_GRAB],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  POLE GRAB",    STYPE_TOGGLE, &gGhostMiscAct[MA_POLEGRAB],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  TREE GRAB",    STYPE_TOGGLE, &gGhostMiscAct[MA_TREEGRAB],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  DOOR",         STYPE_TOGGLE, &gGhostMiscAct[MA_DOOR],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  ELEVATOR",     STYPE_TOGGLE, &gGhostMiscAct[MA_ELEVATOR],    0,0, 0, NULL, NULL, NULL, 1 },
    { "  BOX",          STYPE_TOGGLE, &gGhostMiscAct[MA_BOX],         0,0, 0, NULL, NULL, NULL, 1 },
    { "  CAP SWITCH",   STYPE_TOGGLE, &gGhostMiscAct[MA_CAPSWITCH],   0,0, 0, NULL, NULL, NULL, 1 },
    { "  BCOIN SWITCH", STYPE_TOGGLE, &gGhostMiscAct[MA_BCOINSW],     0,0, 0, NULL, NULL, NULL, 1 },
    { "  SECRET",       STYPE_TOGGLE, &gGhostMiscAct[MA_SECRET],      0,0, 0, NULL, NULL, NULL, 1 },
    { "  COIN",         STYPE_TOGGLE, &gGhostMiscAct[MA_COIN],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  RED COIN",     STYPE_TOGGLE, &gGhostMiscAct[MA_REDCOIN],     0,0, 0, NULL, NULL, NULL, 1 },
    { "  BLUE COIN",    STYPE_TOGGLE, &gGhostMiscAct[MA_BLUECOIN],    0,0, 0, NULL, NULL, NULL, 1 },
    { "HITS", STYPE_HEADER },
    { "  KILL",         STYPE_TOGGLE, &gGhostMiscAct[MA_KILL],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  GOT HIT",      STYPE_TOGGLE, &gGhostMiscAct[MA_HIT],         0,0, 0, NULL, NULL, NULL, 1 },
    { "  BURN",         STYPE_TOGGLE, &gGhostMiscAct[MA_BURN],        0,0, 0, NULL, NULL, NULL, 1 },
    { "  BOWSER GRAB",  STYPE_TOGGLE, &gGhostMiscAct[MA_BOWSERGRAB],  0,0, 0, NULL, NULL, NULL, 1 },
    { "  BOWSER HIT",   STYPE_TOGGLE, &gGhostMiscAct[MA_BOWSERHIT],   0,0, 0, NULL, NULL, NULL, 1 }
};
#define N_GHOSTMISC_ITEMS (s32)(sizeof(sGhostMiscItems)/sizeof(sGhostMiscItems[0]))

static const SubItem sGhostItems[] = {
    { "GHOSTS",          STYPE_TOGGLE, &gGhostsEnabled,   0,0, 0, NULL,                NULL, NULL,            0 },
    { "  RECORD GHOST",  STYPE_TOGGLE, &gGhostRecordOn,   0,0, 0, NULL,                NULL, &gGhostsEnabled,  1, ghost_record_toggle_changed },
    { "    SAVE",        STYPE_CYCLE,  &gGhostSaveMode,   0,0, 3, sGhostSaveLabels,    NULL, &sGhostSaveVis,  1 },
    { "  RACE RENDER", STYPE_CYCLE,  &gGhostRaceRender, 0,0, 3, sGhostRenderLabels,  NULL, &gGhostsEnabled, 1 },
    { "    TRANSPARENCY", STYPE_INT, &gGhostFullTransp, 0,224, 0, NULL,              NULL, &sGhostFullVis,  1 },
    { "  GHOST SOUNDS",STYPE_CYCLE,  &gGhostSoundPitch, 0,0, 3, sGhostSoundLabels,   NULL, &gGhostsEnabled, 1 },
    { "  CONNECTION",  STYPE_CYCLE,  &gGhostBackend,    0,0, 2, sGhostBackendLabels, NULL, &gGhostsEnabled, 1 },
#if PRACTICE_ONLINE_MENU
    { "  ONLINE",      STYPE_TOGGLE, &gGhostOnline,     0,0, 0, NULL,                NULL, &gGhostsEnabled, 1, ghost_online_toggle_changed }
#endif
    /* Removed from the build (menu cleanup): GHOST HUD + its children
       (GTIMER/GLAG/GSPEED/GWKFRAMES/GMISCT), REPLAY LAST, SD TEST, SD WTEST,
       SAVE GHOST, LOAD GHOST. The ghost browser/replay is still reachable via the
       R-cycle (MAIN MENU -> STAGE SELECT -> GHOST BROWSER). */
};
#define N_GHOST_ITEMS (s32)(sizeof(sGhostItems)/sizeof(sGhostItems[0]))
#else
static const SubItem sGhostItems[] = {
    { "COMING SOON", STYPE_LABEL, NULL, 0,0, 0, NULL, NULL, NULL, 0 }
};
#define N_GHOST_ITEMS 1
#endif

/* ---------------------------------------------------------------------------
   VALUES submenu.
   - ANGLE and DUST are ON/OFF only -> shown bottom-right ("Screen").
   - FSPEED / VSPEED / LAG FRAMES: ON/OFF + a BIND child (SCREEN / STARS / LIVES;
     no Coins). A HUD slot is taken by only ONE value (values_bind_fix_* enforces it).
   - CUSTOM: ON/OFF; when ON, SLOT 1..5 appear — press A on a slot to edit its addr.
   --------------------------------------------------------------------------- */
/* (the VALUES table moved into sHudItems — the top-level tab is gone;
   sBindLabels now lives above the HUD table.) */

/* ---------------------------------------------------------------------------
   SAVESTATES submenu
   --------------------------------------------------------------------------- */
/* (SAVESTATES tab removed — its two items live in RESET now) */

/* ---------------------------------------------------------------------------
   SAVEFILE submenu — manipulate the current save for practice routes.
   Each "FOR n STAR" header is an accordion that expands its children.
   --------------------------------------------------------------------------- */
/* Each FOR-n item is a CYCLE: C-Left/C-Right scrolls the state (OFF = does
   nothing), then A APPLIES the selected state ONCE to the current file (the
   action fn). onChange is NULL so scrolling alone never writes the save.
   120 STAR FILE has no state to pick — it is a plain ACTION (hover + A). */
static const char *const sSf0Labels[]   = { "OFF", "DW OUT", "FS OUT" };
static const char *const sSf1Labels[]   = { "OFF", "DW OUT", "DDD OUT", "FS OUT" };
static const char *const sSf16Labels[]  = { "OFF", "4 STAR", "8 STAR", "9 STAR", "15 STAR", "16 STAR" };
static const char *const sSf70Labels[]  = { "OFF", "19 STAR", "20 STAR", "34 STAR", "38 STAR", "39 STAR", "58 STAR" };
static const char *const sSf120Labels[] = { "OFF", "26 STAR", "33 STAR", "42 STAR", "49 STAR",
                                           "52 STAR", "59 STAR", "74 STAR", "103 STAR" };
static const SubItem sSavefileItems[] = {
    { "FOR 0 STAR",   STYPE_CYCLE, &gSfSel0,   0,0, 3, sSf0Labels,    NULL, NULL, 0, sf_change_for0 },
    { "FOR 1 STAR",   STYPE_CYCLE, &gSfSel1,   0,0, 4, sSf1Labels,    NULL, NULL, 0, sf_change_for1 },
    { "FOR 16 STAR",  STYPE_CYCLE, &gSfSel16,  0,0, 6, sSf16Labels,   NULL, NULL, 0, sf_change_for16 },
    { "FOR 70 STAR",  STYPE_CYCLE, &gSfSel70,  0,0, 7, sSf70Labels,   NULL, NULL, 0, sf_change_for70 },
    { "FOR 120 STAR", STYPE_CYCLE, &gSfSel120, 0,0, 9, sSf120Labels,  NULL, NULL, 0, sf_change_for120 },
    { "120 STAR FILE",STYPE_TOGGLE,&gSfFileSel,0,0, 0, NULL,          NULL, NULL, 0, sf_change_file }
};

/* INPUTS page — graphical input display OR raw stick values (exclusive) */
#if PRACTICE_ENABLE_INPUT_DISPLAY
static const SubItem sInputItems[] = {
    { "INPUT DISPLAY", STYPE_TOGGLE, &gInputDisplayEnabled, 0,0, 0, NULL, NULL, NULL, 0 },
    { "STICK VALUES",  STYPE_TOGGLE, &gStickValuesOn,       0,0, 0, NULL, NULL, NULL, 0 }
};
#define N_INPUT_ITEMS (s32)(sizeof(sInputItems)/sizeof(sInputItems[0]))
#endif

#define N_SAVEFILE_ITEMS (s32)(sizeof(sSavefileItems)/sizeof(sSavefileItems[0]))

/* ---------------------------------------------------------------------------
   MODES submenu. CUSTOM is one slot of the settings store.
   --------------------------------------------------------------------------- */
#define PRESET_SLOT_CUSTOM 2
static s32 sPresetVis = 0;   /* CUSTOM is stored */

/* STAR PRACTICE + STAGE RTA: ready made settings over the vanilla look. The own
   settings wait in practice_settings.c, the own save file in savefile_edit.c; both
   come back with OFF. The rows show
   gPresetOn, see build_vis_list. */
static s32 gPracPreset    = 0;
static s32 gStageRtaPreset = 0;
static s32 sCustomMode     = 0;

void practice_menu_preset_config(s32 which) {
    settings_preset_begin(which);
    if (which == MODE_STAR) {
#if PRACTICE_ENABLE_TIMER
        gTimerEnabled     = 1;
        gTimerDisplayMode = TIMER_DISP_GRABX;
        gFadeTimerOn      = 1;
        gSectionTimerOn   = 1;
        gRtaTimerOn       = 0;
#endif
#if PRACTICE_ENABLE_LEVEL_RESET
        gLResetEnabled = 1;
        gResetMode     = 0;            /* LEVEL */
#endif
#if PRACTICE_ENABLE_SAVESTATES
        gSavestatesEnabled   = 1;
        gSavestateLoadMethod = 1;      /* 4x C */
#endif
        gStagePengu = STAGE_PENGU_SMALL;   /* CCM thin penguin */
#if PRACTICE_ENABLE_VALUES
        gValCamOn = 0;                 /* CAM INFO off */
#endif
    } else {
        /* the leaderboard's Stage RTA rules: only the RTA timer and L to the star
           select; no savestates, other timers, HUD values, ghosts, pets, colors or
           stage changes, and the music stays on. The defaults have all that off. */
#if PRACTICE_ENABLE_TIMER
        gTimerEnabled = 0;
        gRtaTimerOn   = 1;
#endif
#if PRACTICE_ENABLE_LEVEL_RESET
        gLResetEnabled = 1;
        gResetMode     = 2;            /* STAR-SEL */
#endif
    }
#if PRACTICE_ENABLE_MISC_COLORS
    gStarColPreset = MCOL_YELLOW;      /* collected stars yellow, not blue */
    misc_colors_star_preset_changed();
#endif
}

static void menu_done(const char *msg);
static void menu_sfx(s32 sound);

/* A practice mode plays on a 120 star file. Before a file is chosen (title, file
   select) this waits for the game to start. */
static s32 sModeFileWait = 0;
extern struct Object *gMarioObject;
extern s32 gPracticeMenuOpenHot;
static void mode_file_apply(void) {
    sModeFileWait = 0;
    savefile_own_keep();
    gSfFileSel = 1;
    sf_change_file();
}
void practice_menu_mode_tick(void) {
    if (!sModeFileWait || gMarioObject == NULL || gPracticeMenuOpenHot) return;
    if (gPresetOn == MODE_STAR || gPresetOn == MODE_RTA) {
        mode_file_apply();
        gSfApplied = 0;
        savefile_flush_pending();
        settings_mark_dirty();
        settings_flush();
    }
    sModeFileWait = 0;
}
static void preset_switch(s32 which, s32 on) {
    s32 jump = gPracticeStarJump;
    if (on) {
        savefile_own_back();           /* from another mode */
        if (which == MODE_CUSTOM) {
            if (settings_preset_begin(which) != 0) menu_sfx(SOUND_MENU_CAMERA_BUZZ);
        } else {
            practice_menu_preset_config(which);
            if (gMarioObject != NULL) mode_file_apply();
            else                      sModeFileWait = 1;
        }
    } else if (gPresetOn == which) {
        settings_preset_end();
        savefile_own_back();
        menu_done("YOUR SETTINGS ARE BACK");
    }
    if (jump && !gPracticeStarJump) star_jump_changed();
    settings_mark_dirty();
}
static void preset_prac_apply(void)     { preset_switch(MODE_STAR, gPracPreset); }
static void preset_stagerta_apply(void) { preset_switch(MODE_RTA, gStageRtaPreset); }
static void preset_custom_apply(void)   { preset_switch(MODE_CUSTOM, sCustomMode); }

static void menu_done(const char *msg) {
    sApplyMsg      = msg;
    sApplyMsgTimer = 60;
    menu_sfx(SOUND_MENU_STAR_SOUND);
}
static void preset_save_action(void) {
    if (settings_preset_save(PRESET_SLOT_CUSTOM) == 0) menu_done("SAVED AS CUSTOM");
    else menu_sfx(SOUND_MENU_CAMERA_BUZZ);
}
static void preset_delete_action(void) {
    if (gPresetOn == MODE_CUSTOM) settings_preset_end();
    settings_mark_dirty();
    if (settings_preset_clear(PRESET_SLOT_CUSTOM) == 0) menu_done("DELETED");
    else menu_sfx(SOUND_MENU_CAMERA_BUZZ);
}
static void reset_all_action(void) {
    settings_apply_defaults();
    gPresetOn = 0;
    savefile_own_back();
    settings_mark_dirty();
    menu_done("ALL SETTINGS RESET");
}
static const SubItem sPresetItems[] = {
    { "STAR PRACTICE",  STYPE_TOGGLE, &gPracPreset,     0,0, 0, NULL, NULL, NULL, 0, preset_prac_apply },
    { "STAGE RTA",      STYPE_TOGGLE, &gStageRtaPreset, 0,0, 0, NULL, NULL, NULL, 0, preset_stagerta_apply },
    { "CUSTOM",         STYPE_TOGGLE, &sCustomMode,     0,0, 0, NULL, NULL, &sPresetVis, 0, preset_custom_apply },
    { "YOUR OWN MODE", STYPE_HEADER },
    { "SAVE AS CUSTOM", STYPE_ACTION, NULL, 0,0, 0, NULL, preset_save_action,   NULL, 0 },
    { "DELETE CUSTOM",  STYPE_ACTION, NULL, 0,0, 0, NULL, preset_delete_action, &sPresetVis, 0 }
};
#define N_PRESET_ITEMS (s32)(sizeof(sPresetItems)/sizeof(sPresetItems[0]))

static const SubItem sSettingsItems[] = {
    { "MODES",     STYPE_LABEL,  NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_PRESETS, 0 },
    { "MUSIC",     STYPE_LABEL,  NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_MUSIC,   0 },
    { "MENU",      STYPE_LABEL,  NULL, 0,0,0, NULL, NULL, NULL, 0, NULL, PAGE_MENUCFG, 0 },
    { "RESET ALL", STYPE_ACTION, NULL, 0,0, 0, NULL, reset_all_action, NULL, 0 }
};
#define N_SETTINGS_ITEMS (s32)(sizeof(sSettingsItems)/sizeof(sSettingsItems[0]))

/* ---------------------------------------------------------------------------
   STAGE submenu — live save-file manipulators (Phase A: save-flag based). Each
   is a cycle whose first value is OFF; a non-OFF value is forced onto the save
   and re-applied on every load (see stage_apply in savefile_edit.c).
   --------------------------------------------------------------------------- */
static const char *const sStageSwitchLabels[] = { "OFF", "UNPRESS", "PRESS", "PRAC" };
static const char *const sStageCannonLabels[] = { "OFF", "OPEN", "CLOSED" };
static const char *const sStageMoatLabels[]   = { "OFF", "FILL", "DRAIN" };
static const char *const sStageToadLabels[]   = { "OFF", "DESPAWN", "SPAWN" };
static const char *const sStageDddSubLabels[] = { "OFF", "SPAWN", "DESPAWN" };
static const char *const sStageTtcLabels[]    = { "OFF", "FAST", "RANDOM", "SLOW", "STOP" };
static const char *const sStageWdwLabels[]    = { "OFF", "LOW", "MID", "HIGH" };
static const char *const sStageMipsLabels[]   = { "OFF", "15 STAR", "50 STAR", "NONE" };
static const char *const sStagePenguLabels[]  = { "OFF", "SMALL", "BIG" };
static const char *const sStageDddMantaLabels[]= { "OFF", "SPAWN", "DESPAWN" };
static const char *const sStageJrbMistLabels[] = { "OFF", "SPAWN", "DESPAWN" };
static const char *const sStageStarTxtLabels[] = { "NORMAL", "1", "3", "8", "30", "50", "70", "OFF" };
static const char *const sStageTxtLabels[]     = { "OFF", "ALWAYS", "ONCE", "NONE" };
/* TOAD/DDD-SUB/SWITCH/MOAT write save flags -> stage_on_change (persist + reapply).
   WDW/MIPS/PENGU are read-at-spawn behaviour/geo hooks (no save flag) -> NULL
   onChange: the choice just sets the global and applies on the next area load. */
static const SubItem sStageItems[] = {
    { "ALL LEVELS", STYPE_HEADER },
    { "CANNONS", STYPE_CYCLE, &gStageCannon, 0,0, 3, sStageCannonLabels, NULL, NULL, 0, stage_on_change },
    { "CAP SWITCH",STYPE_CYCLE,&gStageSwitch, 0,0, 4, sStageSwitchLabels, NULL, NULL, 0, stage_on_change },
    { "START CAP", STYPE_CYCLE, &gStageCap,  0,0, 4, sStageCapLabels,    NULL, NULL, 0, NULL },
    { "SWIM POWER",STYPE_CYCLE, &gStageSwim, 0,0, 14, sSwimLabels,       NULL, NULL, 0, NULL },
    { "FIXED RNG", STYPE_TOGGLE,&gStageRng,  0,0, 0, NULL,               NULL, NULL, 0, NULL },
    { "  SEED",    STYPE_INT,   &gStageSeed, 0,255, 0, NULL,             NULL, &gStageRng, 1, NULL },
    { "CASTLE", STYPE_HEADER },
    { "MOAT",    STYPE_CYCLE, &gStageMoat,   0,0, 3, sStageMoatLabels,   NULL, NULL, 0, stage_on_change },
    { "TOAD",    STYPE_CYCLE, &gStageToad,   0,0, 3, sStageToadLabels,   NULL, NULL, 0, stage_on_change },
    { "MIPS",    STYPE_CYCLE, &gStageMips,   0,0, 4, sStageMipsLabels,   NULL, NULL, 0, NULL },
    { "LEVELS", STYPE_HEADER },
    { "CCM PENGU",STYPE_CYCLE,&gStagePengu,  0,0, 3, sStagePenguLabels,  NULL, NULL, 0, NULL },
    { "DDD SUB", STYPE_CYCLE, &gStageDddSub, 0,0, 3, sStageDddSubLabels, NULL, NULL, 0, stage_on_change },
    { "DDD MANTA",STYPE_CYCLE,&gStageDddManta,0,0, 3, sStageDddMantaLabels, NULL, NULL, 0, NULL },
    { "JRB MIST", STYPE_CYCLE,&gStageJrbMist, 0,0, 3, sStageJrbMistLabels, NULL, NULL, 0, NULL },
    { "TTC CLOCK",STYPE_CYCLE,&gStageTtc,    0,0, 5, sStageTtcLabels,    NULL, NULL, 0, stage_on_change },
    { "WDW WATER",STYPE_CYCLE,&gStageWdw,    0,0, 4, sStageWdwLabels,    NULL, NULL, 0, NULL },
    { "TEXT", STYPE_HEADER },
    { "TXT",      STYPE_CYCLE,&gStageTxt,     0,0, 4, sStageTxtLabels,    NULL, NULL, 0, NULL },
    { "STAR TXT", STYPE_CYCLE,&gStageStarTxt, 0,0, 8, sStageStarTxtLabels, NULL, NULL, 0, NULL }
};
#define N_STAGE_ITEMS (s32)(sizeof(sStageItems)/sizeof(sStageItems[0]))

/* ---------------------------------------------------------------------------
   MUTE submenu — master toggle + nested per-sound list (extensible like the
   timer ACTIONS page; start: Mario's sleep sounds).
   --------------------------------------------------------------------------- */
/* (the MUTE page rows live inside sMusicItems now — only the nested
   per-sound list remains as its own page.) */
#if PRACTICE_ENABLE_SOUND_MUTE
static const SubItem sMuteSoundItems[] = {
    { "SLEEP SOUNDS", STYPE_TOGGLE, &gMuteSleep, 0,0, 0, NULL, NULL, NULL, 0 }
};
#define N_MUTE_SOUND_ITEMS (s32)(sizeof(sMuteSoundItems)/sizeof(sMuteSoundItems[0]))
#endif

/* ---------------------------------------------------------------------------
   Category registry
   --------------------------------------------------------------------------- */
#define N_CATS (s32)(sizeof(sCats)/sizeof(sCats[0]))   /* fix: WAR hartkodiert 9 -> OOB-Freeze nach Tab-Entfernung */
static const char *const sCatNames[] = {
    "PRACTICE", "TIMER", "HUD", "STAGE", "SAVE FILE", "CHALLENGE", "GHOSTS",
    "LOOKS", "SETTINGS"
};
static const char *const sCatHelp[] = {
    "RESETS, STATES, START COINS", "TIMER AND SPLITS", "WHAT THE SCREEN SHOWS",
    "HOW THE LEVELS ARE SET UP", "STARS AND KEYS OF THE FILE", "LOCK MOVES FOR CHALLENGES",
    "RECORD AND RACE YOURSELF",
    "COLORS, PETS, ITEMS", "MODES, MUSIC, MENU"
};
#define CAT_STAGE 3
#define CAT_SAVE  4

typedef struct {
    const SubItem *items;
    s32            count;
} CatDef;

static const CatDef sCats[] = {
    { sPracticeItems, N_PRACTICE_ITEMS },
    { sTimerItems,    N_TIMER_ITEMS    },
    { sHudItems,      N_HUD_ITEMS      },
    { sStageItems,    N_STAGE_ITEMS    },   /* CAT_STAGE */
    { sSavefileItems, N_SAVEFILE_ITEMS },   /* CAT_SAVE */
    { sChallengeItems, N_CHALLENGE_ITEMS },
    { sGhostItems,    N_GHOST_ITEMS    },
    { sLooksItems,    N_LOOKS_ITEMS    },
    { sSettingsItems, N_SETTINGS_ITEMS }
};

/* One line at the bottom for the row under the cursor, found by its variable or
   by the page it opens. At most 29 characters fit. */
typedef struct { const s32 *var; s32 page; const char *text; } HelpDef;
static const HelpDef sHelp[] = {
#if PRACTICE_ENABLE_LEVEL_RESET
    { &gLResetEnabled, 0, "L STARTS THE TRY AGAIN" },
#endif
#if PRACTICE_ENABLE_SAVESTATES
    { &gSavestatesEnabled, 0, "SAVE AND LOAD ANY MOMENT" },
    { &gSavestateLoadMethod, 0, "BUTTONS THAT LOAD THE STATE" },
#endif
    { &gDefCoinOn, 0, "COINS YOU START WITH" },
    { &gDefRedOn, 0, "RED COINS YOU START WITH" },
    { &gPracticeStarJump, 0, "120 STAR TRIPLE JUMP, ALWAYS" },
#if PRACTICE_ENABLE_TIMER
    { &gTimerEnabled, 0, "TIME SINCE THE LEVEL START" },
    { &gTimerDisplayMode, 0, "WHEN THE TIME IS SHOWN" },
    { &gFadeTimerOn, 0, "TIME WHEN THE SCREEN FADES" },
    { &gSectionTimerOn, 0, "KEEPS RUNNING IN SUBAREAS" },
    { &gRealtimerOn, 0, "COUNTS LAG TOO" },
    { &gRtaTimerOn, 0, "TIME FROM THE STAR SELECT" },
#endif
    { NULL, PAGE_MISC_TIMER, "SHOWS THE TIME OF A MOVE" },
    { &gAttemptsOn, 0, "COUNTS TRIES" },
    { NULL, PAGE_INPUT, "STICK AND BUTTONS" },
    { NULL, PAGE_VALUES, "SPEED, ANGLE, POSITION" },
    { NULL, PAGE_HUD_OTHER, "LIVES, COINS, STARS, POWER" },
    { NULL, PAGE_CUST_HUD, "OUTLINE, FONT, COLORS" },
    { NULL, PAGE_HUD_EDIT, "MOVE THINGS ON THE SCREEN" },
    { NULL, PAGE_VALUES_CUSTOM, "PICK A MEMORY ADDRESS" },
    { &gPgfxOutline, 0, "EDGE AROUND TIMER AND VALUES" },
#if PRACTICE_ENABLE_VALUES
    { &gValLagSel, 0, "SHOWN AT STARS OR LIVES" },
    { &gValFSpeedSel, 0, "SHOWN AT STARS OR LIVES" },
    { &gValVSpeedSel, 0, "SHOWN AT STARS OR LIVES" },
    { &gValWkOn, 0, "FRAMES OF YOUR WALL KICKS" },
    { &gValDustOn, 0, "DUST FRAMES" },
    { &gValCustomOn, 0, "WATCH MEMORY ADDRESSES" },
#endif
    { &gStageTxt, 0, "TEXT BOXES IN LEVELS" },
    { &gStageStarTxt, 0, "STAR COUNT MESSAGES" },
    { &gSfSel0, 0, "THE FILE AT THAT POINT" },
    { &gSfSel1, 0, "THE FILE AT THAT POINT" },
    { &gSfSel16, 0, "THE FILE AT THAT POINT" },
    { &gSfSel70, 0, "THE FILE AT THAT POINT" },
    { &gSfSel120, 0, "THE FILE AT THAT POINT" },
    { &gPracPreset, 0, "TIMER, STATES, 120 STARS" },
    { &gStageRtaPreset, 0, "FOR RUNS: CHEATS, GHOSTS OFF" },
    { &sCustomMode, 0, "THE MODE YOU SAVED" },
    { &gSfFileSel, 0, "ALL 120 STARS IN THIS FILE" },
    { &gLevelFullNames, 0, "WHOLE NAMES IN LEVEL SELECT" },
    { NULL, PAGE_MARIO, "MARIO'S COLORS AND CAP" },
    { NULL, PAGE_PETS, "PETS ARE ONLY FOR SHOW" },
    { NULL, PAGE_PRESETS, "SWITCH, OR MAKE YOUR OWN" },
    { &gLrAction, 0, "HOLD R, THEN PRESS L" },
    { &gStageCap, 0, "CAP AT THE START OF A TRY" },
    { &gStageSwim, 0, "SWIM STRENGTH AT THE START" },
    { &gDoorReverse, 0, "L ENTERS FROM THE OTHER SIDE" },
    { &gStageRng, 0, "SAME LUCK ON EVERY TRY" },
    { &gStageSeed, 0, "WHICH LUCK IT IS" }
};
#define N_HELP (s32)(sizeof(sHelp)/sizeof(sHelp[0]))

/* ---------------------------------------------------------------------------
   Level select
   --------------------------------------------------------------------------- */
typedef struct {
    const char *name;
    s16         levelNum;
    s16         area;
    s16         node;      /* spawn/entry warp node */
    s16         arg;       /* warp arg; door-warp bit 0x2 = spawn on far side */
    s16         noActSel;  /* 1 = skip the star/act selector for this warp */
    s16         scenario;  /* PRACTICE_SCENARIO_* (0 = plain warp) */
} LvlEntry;

static const LvlEntry sLevels[] = {
    /* Main courses (painting entry node 0x0A) */
    { "BOB",    LEVEL_BOB,              1, WARP_NODE_0A },
    { "WF",     LEVEL_WF,               1, WARP_NODE_0A },
    { "JRB",    LEVEL_JRB,              1, WARP_NODE_0A },
    { "CCM",    LEVEL_CCM,              1, WARP_NODE_0A },
    { "BBH",    LEVEL_BBH,              1, WARP_NODE_0A },
    { "HMC",    LEVEL_HMC,              1, WARP_NODE_0A },
    { "LLL",    LEVEL_LLL,              1, WARP_NODE_0A },
    { "SSL",    LEVEL_SSL,              1, WARP_NODE_0A },
    { "DDD",    LEVEL_DDD,              1, WARP_NODE_0A },
    { "SL",     LEVEL_SL,               1, WARP_NODE_0A },
    { "WDW",    LEVEL_WDW,              1, WARP_NODE_0A },
    { "TTM",    LEVEL_TTM,              1, WARP_NODE_0A },
    { "THI T",  LEVEL_THI,              2, WARP_NODE_0A },  /* user CUSTOM: L13 A2 N10 */
    { "THI H",  LEVEL_THI,              1, WARP_NODE_0A },
    { "TTC",    LEVEL_TTC,              1, WARP_NODE_0A },
    { "RR",     LEVEL_RR,               1, WARP_NODE_0A },
    /* Bonus stages (vor den Bowser-Stages) */
    { "PSS",    LEVEL_PSS,              1, WARP_NODE_0A },
    { "MC",     LEVEL_COTMC,            1, WARP_NODE_0A },
    { "VC",     LEVEL_VCUTM,            1, WARP_NODE_0A },
    { "AQUA",   LEVEL_SA,               1, WARP_NODE_0A },
    { "WC",     LEVEL_TOTWC,            1, WARP_NODE_0A },
    { "CLOUD",  LEVEL_WMOTR,            1, WARP_NODE_0A },
    /* Bowser courses + fight arenas — interleaved so the row-major 2-column grid
       reads LEFT = the stage, RIGHT = its Bowser fight (user spec):
         WC | CLOUD (above, the two flying bonus stages)
         BITDW | BOWSER 1
         BITFS | BOWSER 2
         BITS | BOWSER 3 */
    { "BITDW",  LEVEL_BITDW,            1, WARP_NODE_0A },
    { "BOWSER 1", LEVEL_BOWSER_1,       1, WARP_NODE_0A },
    { "BITFS",  LEVEL_BITFS,            1, WARP_NODE_0A },
    { "BOWSER 2", LEVEL_BOWSER_2,       1, WARP_NODE_0A },
    { "BITS",   LEVEL_BITS,             1, WARP_NODE_0A },
    { "BOWSER 3", LEVEL_BOWSER_3,       1, WARP_NODE_0A },
    /* Castle / hub — correct entrance nodes (0x0A here was wrong: it maps to
       painting/airborne source-warps, e.g. lobby 0x0A = PSS painting, area-2
       0x0A = WMOTR warp). */
    { "BASEMENT", LEVEL_CASTLE,           3, 0, 5 },  /* key-door entry — CUSTOM-captured: L6 A3 N0 G5 (verified) */
    { "GROUNDS",  LEVEL_CASTLE_GROUNDS,   1, WARP_NODE_04 },  /* intro-pipe spawn (-1328,260,4664) */
    { "UPSTAIRS", LEVEL_CASTLE,           2, WARP_NODE_01 },  /* upstairs door, correct side */
    { "LOBBY",    LEVEL_CASTLE,           1, WARP_NODE_1F },  /* exit-to-castle spawn (lobby center) */
    { "CRTYARD",  LEVEL_CASTLE_COURTYARD, 1, WARP_NODE_01, 0x2 }  /* lobby door, far side -> face courtyard */
};
#define N_LEVELS        33
/* SETTINGS > MENU > FULL NAMES, same order as sLevels; at most 27 characters */
static const char *const sLevelFull[] = {
    "BOB-OMB BATTLEFIELD", "WHOMP'S FORTRESS", "JOLLY ROGER BAY", "COOL, COOL MOUNTAIN",
    "BIG BOO'S HAUNT", "HAZY MAZE CAVE", "LETHAL LAVA LAND", "SHIFTING SAND LAND",
    "DIRE, DIRE DOCKS", "SNOWMAN'S LAND", "WET-DRY WORLD", "TALL, TALL MOUNTAIN",
    "TINY-HUGE ISLAND TINY", "TINY-HUGE ISLAND HUGE", "TICK TOCK CLOCK", "RAINBOW RIDE",
    "PRINCESS'S SECRET SLIDE", "CAVERN OF THE METAL CAP", "VANISH CAP UNDER THE MOAT",
    "SECRET AQUARIUM", "TOWER OF THE WING CAP", "WING MARIO OVER THE RAINBOW",
    "BOWSER IN THE DARK WORLD", "BOWSER 1", "BOWSER IN THE FIRE SEA", "BOWSER 2",
    "BOWSER IN THE SKY", "BOWSER 3",
    "CASTLE BASEMENT", "CASTLE GROUNDS", "CASTLE UPSTAIRS", "CASTLE LOBBY", "CASTLE COURTYARD"
};
typedef char LevelFullFits[(sizeof(sLevelFull) / sizeof(sLevelFull[0]) == N_LEVELS
                            && sizeof(sLevels) / sizeof(sLevels[0]) == N_LEVELS) ? 1 : -1];
#define LVL_CUSTOM_IDX  N_LEVELS          /* the CUSTOM pseudo-entry */
#define LVL_OTHER_IDX   (N_LEVELS + 1)    /* the OTHER> pseudo-entry */
#define N_SEL           (N_LEVELS + 2)    /* levels + CUSTOM + OTHER */

/* "OTHER" page: sub-area warps that have no painting entry. DDD SUB uses the
   practice-added spawn node (levels/ddd/script.c area 2). */
static const LvlEntry sLevelsOther[] = {
    { "SSL PYRAMID", LEVEL_SSL, 2, WARP_NODE_0A, 0, 1 },  /* inside, ground entry */
    { "SSL PYR TOP", LEVEL_SSL, 2, WARP_NODE_14, 0, 1 },  /* inside, top drop-in */
    { "IGLOO",       LEVEL_SL,  2, WARP_NODE_0A, 0, 1 },
    { "JRB SHIP",    LEVEL_JRB, 2, WARP_NODE_0A, 0, 1 },
    { "TTM SLIDE",   LEVEL_TTM, 2, WARP_NODE_0A, 0, 1 },
    { "CCM SLIDE",   LEVEL_CCM, 2, WARP_NODE_0A, 0, 1 },
    { "DDD SUB",     LEVEL_DDD, 2, WARP_NODE_0A, 0, 1 },
    { "LLL VOLCANO", LEVEL_LLL, 2, WARP_NODE_0A, 0, 1 },
    { "THI WIGGLER", LEVEL_THI, 3, WARP_NODE_0B, 0, 1 },  /* drop into the wiggler room */
    { "THI CAVE",    LEVEL_THI, 3, WARP_NODE_0A, 0, 1 },  /* captured L13 A3 N10 (area-3 entry) */
    /* spawn in the WDW main<->town tunnel (area 2 = downtown). Area 2 has
       no spawn warp node, so one is injected at runtime (engine_glue). The
       scenario forces the town water LOW on entry + after every L-reset. */
    { "WDW TOWN",    LEVEL_WDW, 2, WARP_NODE_0A, 0, 1, PRACTICE_SCENARIO_WDW_TOWN }
    /* LAKITU SKIP removed (user request) — the warp/spawn could not reproduce
       the start cleanly (cam shake/flip; the savestate-restore variant crashed). The
       PRACTICE_SCENARIO_LAKITU_SKIP plumbing remains but is now unreachable (no menu
       entry sets it), so it is inert; left in place to avoid touching the shared
       WDW-town / 15HMC scenario code paths. */
};
#define N_OTHER (s32)(sizeof(sLevelsOther)/sizeof(sLevelsOther[0]))
static s32 sOthCursor = 0;
static s32 sOthScroll = 0;
/* the full names need the whole width */
#define LVL_COLS  (gLevelFullNames ? 1 : 2)
#define LVL_TOP   158            /* first row baseline (below page header) */
/* MARIO 64 font: 1.2x row pitch + fewer rows per page (rest scrolls). Other
   styles keep the vanilla 18/8 grid. Accessors so every call site follows. */
#define LVL_STEP_BASE 18
#define LVL_VIS_BASE  8
static s32 lvl_step(void) {
    return (gPgfxStyle == PGFX_STYLE_SM64) ? 22 : LVL_STEP_BASE;
}
static s32 lvl_vis(void) {
    return (gPgfxStyle == PGFX_STYLE_SM64) ? 6 : LVL_VIS_BASE;
}
#define LVL_VIS   lvl_vis()      /* visible rows (scrolls beyond) */
#define LVL_STEP  lvl_step()
#define LVL_COL0_X  10
#define LVL_COL1_X  165
/* depth-1 (variation list) tight layout: stack names ~5px apart, not a full row.
   MARIO 64 font is 16px tall + wider, so the line pitch / gap grow and the wrap
   threshold is pixel-derived (never run off the right edge). */
#define GB_VLINE_H_BASE 9
#define GB_VAR_GAP_BASE 5
static s32 gb_vline(void) { return (gPgfxStyle == PGFX_STYLE_SM64) ? 18 : GB_VLINE_H_BASE; }
static s32 gb_vgap(void)  { return (gPgfxStyle == PGFX_STYLE_SM64) ? 8  : GB_VAR_GAP_BASE; }
#define GB_VLINE_H gb_vline()
#define GB_VAR_GAP gb_vgap()

/* left edge where wrapped names start (after the ">" cursor column) */
#define GB_WRAP_X (MX_LEFT + PGFX_SP + 2)
/* chars that fit on one line before the right edge, for the current font */
static s32 gb_maxc(void) {
    s32 m = (300 - GB_WRAP_X) / gPgfxSP;
    if (m < 6)  m = 6;
    if (m > 38) m = 38;
    return m;
}
static s32 gb_name_lines(const char *s) {
    s32 len = 0;
    while (s[len]) len++;
    return (len > gb_maxc()) ? 2 : 1;
}

static s32 sLvlCol    = 0;
static s32 sLvlRow    = 0;
static s32 sLvlScroll = 0;

/* Custom warp slot: captured (hold Z on CUSTOM) from the engine's last entrance. */
extern s32 gPracticeEntryNode;
extern s32 gPracticeEntryArg;
extern s32 gPracticeEntryOther;   /* 1 = entered via an OTHER warp (blocks ghost record) */
extern u8  gLastCompletedCourseNum;   /* save_file.c — read by the course-complete save screen */
extern u8  gLastCompletedStarNum;
extern u8  gGotFileCoinHiScore;
#if PRACTICE_ENABLE_GHOSTS
extern s8   gLevelToCourseNumTable[];              /* save_file.h — level -> course */
#endif
static s32 sCustValid = 0;
static s16 sCustLevel = 0;
static s16 sCustArea  = 0;
static s16 sCustNode  = 0;
static s16 sCustArg   = 0;
static s32 sCustHasCam = 0;   /* 1 = the current CUSTOM target has a camera snapshot (Z-capture) */

#define LVL_ROWS_TOTAL  ((N_SEL + LVL_COLS - 1) / LVL_COLS)
static s32 lvl_index(void) { return sLvlRow * LVL_COLS + sLvlCol; }

/* FULL NAMES may have changed (menu, preset, reset): keep the same level chosen */
static void lvl_fix_cursor(void) {
    static s32 sCols = 2;
    s32 idx;
    if (sCols != LVL_COLS) {
        idx     = sLvlRow * sCols + sLvlCol;
        sCols   = LVL_COLS;
        sLvlRow = idx / sCols;
        sLvlCol = idx % sCols;
    }
    if (sLvlRow < sLvlScroll) sLvlScroll = sLvlRow;
    if (sLvlRow >= sLvlScroll + LVL_VIS) sLvlScroll = sLvlRow - LVL_VIS + 1;
}

/* ---------------------------------------------------------------------------
   Open / Close
   --------------------------------------------------------------------------- */
static s32 sOpen_flag = 0;
s32 gPracticeMenuOpenHot = 0;   /* extern mirror — hot paths read the
                                   VARIABLE instead of paying a cold call */
#if PRACTICE_DIAG_KILL
s32  practice_menu_is_open(void) { return 0; }
#else
s32  practice_menu_is_open(void) { return sOpen_flag; }
#endif
/* MUSIC mode + PLAYBACK menu-mute enforcement. Called EVERY FRAME from
   practice_global_update so the chosen mode holds everywhere (across level loads,
   star-select, star-dance jingles) — an event-driven apply got overwritten by the
   game restarting music on every transition.

   Background music can't be silenced by channel-volume tricks (the playing
   sequence re-sets channel volumes every frame) nor by set_audio_muted (only
   SOFTENS — MUTE_BEHAVIOR_SOFTEN). The reliable way is to fade the sequence player
   to 0 each frame and replay the *current* track when music turns back on. The
   star-dance fanfare plays on SEQ_PLAYER_ENV, so that player is silenced too.

   Boot-safe: `sArmed` stays 0 (and we touch NOTHING) until the user actually
   selects a non-default mode in-game — so the audio engine is never poked at boot
   (that black-screens). */
static u16 sSavedMusic = 0xFFFF;
/* Read by play_music (audio/external.c): when set, background (LEVEL) music is
   blocked from starting — kills level-load music at the source for SFX-only/NONE. */
s32 gPracticeSuppressLevelMusic = 0;

static f32 sPbSavedVol[2];   /* PLAYBACK-OFF: saved player volumes */
static f32 sPbSavedFade[2];  /*               saved fade volumes */

void practice_menu_audio_enforce(void) {
    static s32 sArmed       = 0;
    static s32 sPrevMusicOff = 0;
    static s32 sPrevSfxOff   = 0;
    static s32 sPrevPbMute   = 0;
    s32 playbackMute, musicOff, sfxOff;

#if PRACTICE_DIAG_KILL
    (void) playbackMute; (void) musicOff; (void) sfxOff; return;
#endif
    playbackMute = (!gMenuPlayback && sOpen_flag);
    if (gAudioMode != AUDIO_MUSIC_SFX || playbackMute) sArmed = 1;
    if (!sArmed) return;

    /* MUSIC mode (persistent) — PLAYBACK off is a separate temporary master mute. */
    musicOff = (gAudioMode == AUDIO_NONE) || (gAudioMode == AUDIO_SFX_ONLY);
    sfxOff   = (gAudioMode == AUDIO_NONE) || (gAudioMode == AUDIO_MUSIC_ONLY);
    gPracticeSuppressLevelMusic = musicOff;   /* block bg-music starts at source */

    if (musicOff) {
        /* Steady-state guard: once everything is muted, skip the
           per-frame re-mute — seq_player_fade_out + the volume stores poked
           audio-thread state EVERY frame with music off. Only act while
           something became audible again (level load restarted a player). */
        if (gSequencePlayers[SEQ_PLAYER_LEVEL].volume     != 0.0f
         || gSequencePlayers[SEQ_PLAYER_LEVEL].fadeVolume != 0.0f
         || gSequencePlayers[SEQ_PLAYER_ENV].volume       != 0.0f
         || gSequencePlayers[SEQ_PLAYER_ENV].fadeVolume   != 0.0f) {
            u16 cur = get_current_background_music();
            if (cur != (u16) -1) sSavedMusic = cur;    /* keep the CURRENT track */
            seq_player_fade_out(SEQ_PLAYER_LEVEL, 1);   /* bg music -> 0 */
            seq_player_fade_out(SEQ_PLAYER_ENV, 1);     /* jingles / star-dance -> 0 */
            /* HARD zero the volume too — fade_out ramps, which lets freshly-
               started music (e.g. on level load) sound for a frame before it
               fades. Setting the player volume directly to 0 is instant. */
            gSequencePlayers[SEQ_PLAYER_LEVEL].volume     = 0.0f;
            gSequencePlayers[SEQ_PLAYER_LEVEL].fadeVolume = 0.0f;
            gSequencePlayers[SEQ_PLAYER_ENV].volume       = 0.0f;
            gSequencePlayers[SEQ_PLAYER_ENV].fadeVolume   = 0.0f;
        }
    } else if (sPrevMusicOff) {
        /* INSTANT wieder an — der Mute-Pfad hat die Player-Volumes hart
           genullt; ohne Restore spielt der Restart stumm bis zum Level-Reload */
        gSequencePlayers[SEQ_PLAYER_LEVEL].volume     = 1.0f;
        gSequencePlayers[SEQ_PLAYER_LEVEL].fadeVolume = 1.0f;
        gSequencePlayers[SEQ_PLAYER_ENV].volume       = 1.0f;
        gSequencePlayers[SEQ_PLAYER_ENV].fadeVolume   = 1.0f;
        seq_player_unlower_volume(SEQ_PLAYER_LEVEL, 1);
        {
            /* die Musik der AKTUELLEN Area spielen — sSavedMusic ist vom
               Mute-Zeitpunkt (anderes Level!) und die Queue stale, weil
               Music-OFF die Level-Starts an der Quelle unterdrueckt hat. */
            u16 target = (u16) -1;
            if (gCurrentArea != NULL) target = gCurrentArea->musicParam2;
            if (target == 0 || target == (u16) -1) target = sSavedMusic;
            if (target != (u16) -1) {
                u16 c = get_current_background_music();
                if (c != (u16) -1 && c != (u16)(target & 0xFF)) {
                    stop_background_music(c);   /* stale Track aus der Queue */
                }
                play_music(SEQ_PLAYER_LEVEL, target, 1);
            }
        }
    }
    sPrevMusicOff = musicOff;

    if (sfxOff) {
        sound_banks_disable(SEQ_PLAYER_SFX, SOUND_BANKS_ALL);
    } else if (sPrevSfxOff) {
        sound_banks_enable(SEQ_PLAYER_SFX, SOUND_BANKS_ALL);
    }
    sPrevSfxOff = sfxOff;

    /* PLAYBACK off = while the menu is open the GAME is fully muted (music,
       jingles, env, all game SFX) — but the MENU sound bank stays enabled so
       navigation clicks are audible. PLAYBACK on = game audio just keeps
       playing (star jingle etc. continue during the menu). */
    if (playbackMute != sPrevPbMute) {
        if (playbackMute) {
            /* hard-zero the player volumes (saved + restored on close). The
               muted flag and the lower_volume duck both fail for some tracks
               (castle theme); volume*fadeVolume = 0 silences EVERYTHING.
               Position keeps advancing -> resume in place. */
            sPbSavedVol[0]  = gSequencePlayers[SEQ_PLAYER_LEVEL].volume;
            sPbSavedFade[0] = gSequencePlayers[SEQ_PLAYER_LEVEL].fadeVolume;
            sPbSavedVol[1]  = gSequencePlayers[SEQ_PLAYER_ENV].volume;
            sPbSavedFade[1] = gSequencePlayers[SEQ_PLAYER_ENV].fadeVolume;
            gSequencePlayers[SEQ_PLAYER_LEVEL].volume     = 0.0f;
            gSequencePlayers[SEQ_PLAYER_LEVEL].fadeVolume = 0.0f;
            gSequencePlayers[SEQ_PLAYER_ENV].volume       = 0.0f;
            gSequencePlayers[SEQ_PLAYER_ENV].fadeVolume   = 0.0f;
            sound_banks_disable(SEQ_PLAYER_SFX,
                                SOUND_BANKS_ALL & ~(1 << SOUND_BANK_MENU));
        } else {
            gSequencePlayers[SEQ_PLAYER_LEVEL].volume     = sPbSavedVol[0];
            gSequencePlayers[SEQ_PLAYER_LEVEL].fadeVolume = sPbSavedFade[0];
            gSequencePlayers[SEQ_PLAYER_ENV].volume       = sPbSavedVol[1];
            gSequencePlayers[SEQ_PLAYER_ENV].fadeVolume   = sPbSavedFade[1];
            if (!sfxOff) {
                sound_banks_enable(SEQ_PLAYER_SFX,
                                   SOUND_BANKS_ALL & ~(1 << SOUND_BANK_MENU));
            }
        }
        sPrevPbMute = playbackMute;
    }
}

s32 practice_menu_repos_active(void) {
#if PRACTICE_ENABLE_HUD_REPOSITION
    return sOpen_flag && sPage == PAGE_HUD_EDIT;
#else
    return 0;
#endif
}

static s32 sSwallowOpenFrame = 0;   /* eat the opening DPAD press */

void practice_menu_open(void) {
    sOpen_flag = 1;   /* page/cursors persist from the last close */
    gPracticeMenuOpenHot = 1;
    sSwallowOpenFrame = 1;   /* the DPAD-Down that opened us must NOT navigate */
#if PRACTICE_ENABLE_HUD_REPOSITION
    if (sPage == PAGE_HUD_EDIT) hud_repos_open();   /* re-arm the editor */
#endif
    if (gMenuSound) play_sound(SOUND_MENU_PAUSE, gGlobalSoundSource);
}
void practice_menu_close(void) {
    sOpen_flag = 0;   /* keep sPage and all cursors — reopen where you left */
    gPracticeMenuOpenHot = 0;
    savefile_flush_pending();   /* ONE deferred save-file EEPROM write */
#if PRACTICE_ENABLE_SETTINGS
    settings_flush();   /* ONE write, only if something actually changed */
#endif
#if PRACTICE_ENABLE_HUD_REPOSITION
    if (sPage == PAGE_HUD_EDIT) hud_repos_close();
#endif
    if (gMenuSound) play_sound(SOUND_MENU_PAUSE, gGlobalSoundSource);
#if PRACTICE_ENABLE_FRAME_COUNTER
    {
        /* the menu-close EEPROM settings write stalls frames — that is
           not gameplay lag, keep it out of the L: counter */
        extern void frame_counter_skip_gap(void);
        frame_counter_skip_gap();
    }
#endif
}

/* Play a menu sound (gated by the MENU SOUND toggle). */
static void menu_sfx(s32 soundBits) {
    if (gMenuSound) play_sound(soundBits, gGlobalSoundSource);
}

/* ---------------------------------------------------------------------------
   Which item list the submenu pages currently show. PAGE_TIMER_ACTIONS is the
   nested per-action page; every other submenu draws its category's items.
   --------------------------------------------------------------------------- */
static void page_list(s32 page, const SubItem **items, s32 *count) {
#if PRACTICE_ENABLE_SOUND_MUTE
    if (page == PAGE_MUTE_SOUNDS) { *items = sMuteSoundItems; *count = N_MUTE_SOUND_ITEMS; return; }
#endif
    if (page == PAGE_PRESETS) { *items = sPresetItems;  *count = N_PRESET_ITEMS;  return; }
    if (page == PAGE_CHALLENGE) { *items = sRunItems; *count = N_RUN_ITEMS; return; }
#if PRACTICE_ENABLE_VALUES
    if (page == PAGE_VALUES)  { *items = sValuesItems;  *count = N_VALUES_ITEMS;  return; }
#endif
#if PRACTICE_ENABLE_INPUT_DISPLAY
    if (page == PAGE_INPUT)   { *items = sInputItems;   *count = N_INPUT_ITEMS;   return; }
#endif
    if (page == PAGE_HUD_OTHER) { *items = sHudOtherItems; *count = N_HUD_OTHER_ITEMS; return; }
    if (page == PAGE_HUD_COLOR) { *items = sHudColorItems; *count = N_HUDCOLOR_ITEMS; return; }
    if (page == PAGE_CUST_HUD)  { *items = sCustHudItems;  *count = N_CUSTHUD_ITEMS;  return; }
    if (page == PAGE_ID_COLOR)  { *items = sIdColorItems;  *count = N_IDCOLOR_ITEMS;  return; }
    if (page == PAGE_MARIO)   { *items = sMarioItems;   *count = N_MARIO_ITEMS;   return; }
    if (page == PAGE_PETS)    { *items = sPetItems;     *count = N_PET_ITEMS;     return; }
    if (page == PAGE_MUSIC)   { *items = sMusicItems;   *count = N_MUSIC_ITEMS;   return; }
    if (page == PAGE_MENUCFG) { *items = sMenuCfgItems; *count = N_MENUCFG_ITEMS; return; }
#if PRACTICE_ENABLE_MISC_COLORS
    if (page == PAGE_STARCOL) { *items = sStarColItems; *count = N_STARCOL_ITEMS; return; }
    if (page == PAGE_COINS)   { *items = sCoinSelItems; *count = N_COINSEL_ITEMS; return; }
    if (page == PAGE_COIN_Y)  { *items = sCoinYItems;   *count = N_COINCOL_ITEMS; return; }
    if (page == PAGE_COIN_B)  { *items = sCoinBItems;   *count = N_COINCOL_ITEMS; return; }
    if (page == PAGE_COIN_R)  { *items = sCoinRItems;   *count = N_COINCOL_ITEMS; return; }
#endif
#if PRACTICE_ENABLE_CAP_EMBLEM
    if (page == PAGE_EMBLEM)  { *items = sEmblemItems;  *count = N_EMBLEM_ITEMS;  return; }
    if (page == PAGE_MISC_TIMER) { *items = sMiscTimerItems; *count = N_MISCTIMER_ITEMS; return; }
#endif
#if PRACTICE_ENABLE_GHOSTS
    if (page == PAGE_GHOST_MISCT) { *items = sGhostMiscItems; *count = N_GHOSTMISC_ITEMS; return; }
#endif
    *items = sCats[sActiveCategory].items;
    *count = sCats[sActiveCategory].count;
}

/* ---------------------------------------------------------------------------
   Visible-list builder for the current submenu / nested page
   --------------------------------------------------------------------------- */
static void build_vis_list(void) {
    const SubItem *items;
    s32 count;
    s32 i;

    sItemSel = gPracticeHoldItem <= 6 ? gPracticeHoldItem : 0;
    sCarrySel = gPracticeHoldItem > 6 ? gPracticeHoldItem - 6 : 0;
#if PRACTICE_ENABLE_GHOSTS
    /* GHOST HUD rows are visible only when the master GHOSTS toggle AND the
       GHOST HUD group toggle are both on (single-flag showWhen needs this
       combined). Cheap, menu-only. */
    sGhostHudVis  = (gGhostsEnabled && gGhostHud) ? 1 : 0;
    sGhostSaveVis = (gGhostsEnabled && gGhostRecordOn) ? 1 : 0;
    sGhostFullVis = (gGhostsEnabled && gGhostRaceRender == GHOST_RENDER_FULL) ? 1 : 0;
#endif
    sPresetVis = settings_preset_used(PRESET_SLOT_CUSTOM);
    gPracPreset     = gPresetOn == MODE_STAR;
    gStageRtaPreset = gPresetOn == MODE_RTA;
    sCustomMode     = gPresetOn == MODE_CUSTOM;
    page_list(sPage, &items, &count);
    sVisCount = 0;
    for (i = 0; i < count && sVisCount < MAX_VIS; i++) {
        const SubItem *it = &items[i];
        if (it->showWhen == NULL || *it->showWhen != 0) {
            sVisList[sVisCount++] = it;
        }
    }
    /* Clamp cursor after dynamic changes */
    if (sSubCursor >= sVisCount) sSubCursor = sVisCount > 0 ? sVisCount - 1 : 0;
    if (sSubScrollOff > sSubCursor) sSubScrollOff = sSubCursor;
    if (sSubScrollOff + ROWS_VIS <= sSubCursor) sSubScrollOff = sSubCursor - ROWS_VIS + 1;
    if (sSubScrollOff < 0) sSubScrollOff = 0;
    /* a list never starts on its group title */
    while (sSubCursor < sVisCount - 1 && sVisList[sSubCursor]->stype == STYPE_HEADER) sSubCursor++;
}

/* one row up or down, wrapping, past group titles */
static void sub_move(s32 dir) {
    s32 n = sVisCount;
    do {
        sSubCursor += dir;
        if (sSubCursor < 0) sSubCursor = sVisCount - 1;
        if (sSubCursor >= sVisCount) sSubCursor = 0;
    } while (sVisList[sSubCursor]->stype == STYPE_HEADER && --n > 0);
    if (sSubCursor < sSubScrollOff) sSubScrollOff = sSubCursor;
    if (sSubCursor >= sSubScrollOff + ROWS_VIS) sSubScrollOff = sSubCursor - ROWS_VIS + 1;
    /* keep the title above the first row of a group in view */
    if (sSubScrollOff > 0 && sSubCursor == sSubScrollOff
        && sVisList[sSubCursor - 1]->stype == STYPE_HEADER) sSubScrollOff--;
    menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
}

/* Enter the nested page declared on a CYCLE item (e.g. DISPLAY -> ACTIONS),
   remembering the parent page and its cursor for B. */
static void enter_sub_page(s32 page) {
    sNavActive = 0;   /* a held Right must not go on in the new page */
    if (sNavDepth < NAV_DEPTH) {
        sNavStack[sNavDepth].page   = sPage;
        sNavStack[sNavDepth].cursor = sSubCursor;
        sNavStack[sNavDepth].scroll = sSubScrollOff;
        sNavDepth++;
    }
    sPage         = page;
    sSubCursor    = 0;
    sSubScrollOff = 0;
    sHoldDir      = 0;
    sHoldFrames   = 0;
}

/* editing a race-relevant setting (STAGE / SAVE FILE, or the start coins) while a
   race is live invalidates the race world, so abort it. The abort is a no-op when
   not racing, so this is safe to call after any such edit. */
static void menu_notify_race_relevant_edit(void) {
#if PRACTICE_ENABLE_GHOSTS
    const s32 *v = (sSubCursor < sVisCount) ? sVisList[sSubCursor]->var : NULL;
    s32 relevant = v == &gDefCoinOn || v == &gDefCoinCount || v == &gDefRedOn || v == &gDefRedCount
                || (sPage == PAGE_SUBMENU
                    && (sActiveCategory == CAT_STAGE || sActiveCategory == CAT_SAVE));
    if (relevant) ghost_abort_race();
#endif
}

/* Changing ANY setting while a replay is live is forbidden: fully ABORT the replay
   and do a normal L-reset — a clean fresh try in the level with NO ghost / replay /
   race (as if you just respawned normally). ghost_abort_replay tears the replay down
   to IDLE + restores the user's world; practice_request_level_reset queues a normal
   L-reset for the next gameplay frame (deferred so it's safe from the open menu — and
   since the ghost is now IDLE, that reset is a plain reset, not a re-replay). Only
   fires from the value-edit handlers below (plain navigation never triggers it). */
static void menu_notify_replay_edit(void) {
#if PRACTICE_ENABLE_GHOSTS
    if (ghost_replay_active()) {
        ghost_abort_replay();
        ghost_record_block();            /* this kicked-out try must NOT record — manual L-reset required first */
        practice_request_level_reset();
    }
#endif
}

/* ---------------------------------------------------------------------------
   SubItem activation
   --------------------------------------------------------------------------- */
static void sub_activate(const SubItem *it) {
    if (!it) return;
    if (it->stype == STYPE_TOGGLE && it->var) {
        *it->var ^= 1;
        if (it->onChange) it->onChange();
    } else if (it->stype == STYPE_CYCLE && it->var) {
        *it->var = (*it->var + 1) % it->cycleMax;
        if (it->onChange) it->onChange();
    }
    menu_notify_race_relevant_edit();
    menu_notify_replay_edit();
    sf_applied_feedback();
    /* (ACTION items are run directly by the A handler — they stay in the menu
       so the APPLIED! feedback is visible.) */
    menu_sfx(SOUND_MENU_CHANGE_SELECT);
#if PRACTICE_ENABLE_SETTINGS
    settings_mark_dirty();
#endif
}

static void sub_cycle_back(const SubItem *it) {
    if (!it) return;
    if (it->stype == STYPE_CYCLE && it->var) {
        *it->var = (*it->var + it->cycleMax - 1) % it->cycleMax;
        if (it->onChange) it->onChange();
    } else if (it->stype == STYPE_TOGGLE && it->var) {
        *it->var ^= 1;
        if (it->onChange) it->onChange();
    }
    menu_notify_race_relevant_edit();
    menu_notify_replay_edit();
    sf_applied_feedback();
    menu_sfx(SOUND_MENU_CHANGE_SELECT);
#if PRACTICE_ENABLE_SETTINGS
    settings_mark_dirty();
#endif
}

static void sub_int_change(const SubItem *it, s32 delta) {
    s32 v;
    s32 renderOnly = 0;
    if (!it || it->stype != STYPE_INT || !it->var) return;
#if PRACTICE_ENABLE_GHOSTS
    /* Bug#2: the FULL-render TRANSPARENCY row is a coarse, RENDER-ONLY value — step by
       16 (0..224 in ~15 notches) and SKIP the race/replay-abort notify below, so tweaking
       the puppet's alpha can never tear down a live race or replay (it's purely cosmetic). */
    if (it->var == &gGhostFullTransp) { delta = (delta > 0) ? 16 : -16; renderOnly = 1; }
#endif
    v = *it->var + delta;
    if (v < it->imin) v = it->imin;
    if (v > it->imax) v = it->imax;
    *it->var = v;
    if (it->onChange) it->onChange();
    if (!renderOnly) {
        menu_notify_race_relevant_edit();
        menu_notify_replay_edit();
    }
    menu_sfx(SOUND_MENU_CHANGE_SELECT);
#if PRACTICE_ENABLE_SETTINGS
    settings_mark_dirty();
#endif
}

/* ---------------------------------------------------------------------------
   Z-hold-to-reset: snapshot every menu var's default at boot, then restore the
   active category's vars when Z is held.
   --------------------------------------------------------------------------- */
#define MAX_DEFAULTS 200
static s32 *sDefVar[MAX_DEFAULTS];
static s32  sDefVal[MAX_DEFAULTS];
static s32  sDefCount    = 0;
static s32  sDefCaptured = 0;
static s32  sZHold       = 0;
#define ZHOLD_FRAMES (PRACTICE_FPS / 2)   /* ~0.5 s */

static void capture_list(const SubItem *it, s32 n) {
    s32 i;
    for (i = 0; i < n && sDefCount < MAX_DEFAULTS; i++) {
        if (it[i].var) {
            sDefVar[sDefCount] = it[i].var;
            sDefVal[sDefCount] = *it[i].var;
            sDefCount++;
        }
    }
}

/* pages without their own reset that Z resets like a category */
static s32 page_resets(s32 page) {
    return page == PAGE_VALUES || page == PAGE_INPUT || page == PAGE_HUD_OTHER
        || page == PAGE_MISC_TIMER || page == PAGE_CHALLENGE;
}

/* Called at boot BEFORE the stored settings are read: these are the values Z
   goes back to. */
void practice_menu_capture_defaults(void) {
    const SubItem *it;
    s32 c, n;
    if (sDefCaptured) return;
    sDefCaptured = 1;
    for (c = 0; c < N_CATS; c++) capture_list(sCats[c].items, sCats[c].count);
    for (c = 0; c <= PAGE_CHALLENGE; c++) {
        if (!page_resets(c) || c == PAGE_CHALLENGE) continue;   /* a tab too */
        page_list(c, &it, &n);
        capture_list(it, n);
    }
}

static void reset_list(const SubItem *it, s32 n) {
    s32 i, j;
    for (i = 0; i < n; i++) {
        if (!it[i].var) continue;
        for (j = 0; j < sDefCount; j++) {
            if (sDefVar[j] == it[i].var) { *it[i].var = sDefVal[j]; break; }
        }
        if (it[i].onChange) it[i].onChange();
    }
}

static void reset_category(s32 cat) {
    const SubItem *it = sCats[cat].items, *sub;
    s32 n = sCats[cat].count, i, m;
    reset_list(it, n);
    for (i = 0; i < n; i++) {
        if (it[i].enterPage != 0 && page_resets(it[i].enterPage)) {
            page_list(it[i].enterPage, &sub, &m);
            reset_list(sub, m);
        }
    }
}

/* ---------------------------------------------------------------------------
   Submenu update
   --------------------------------------------------------------------------- */
static s32 action_asks(const SubItem *it) {
    if (it->action == preset_save_action) return sPresetVis;   /* would overwrite */
    return it->action == preset_delete_action || it->action == reset_all_action;
}

static void update_submenu(void) {
    u16 p = gPlayer1Controller->buttonPressed;
    u16 d = gPlayer1Controller->buttonDown;
    const SubItem *cur;

    /* Z held ~1 s on a category submenu resets that category to defaults
       Same hold on the color pages resets that page's colors to vanilla. */
    if ((sPage == PAGE_SUBMENU || page_resets(sPage)) && (d & Z_TRIG)) {
        if (++sZHold == ZHOLD_FRAMES) {
            s32 transpReset = 0;
#if PRACTICE_ENABLE_GHOSTS
            /* Bug#2: Z-hold while HOVERING the TRANSPARENCY row resets ONLY that value
               to its default (0 = solid), not the whole GHOSTS category. The hovered row
               is stable during the 0.5s hold, so reading last frame's sVisList is safe. */
            {
                const SubItem *zh = (sVisCount > 0 && sSubCursor < sVisCount)
                                    ? sVisList[sSubCursor] : NULL;
                if (zh && zh->var == &gGhostFullTransp) {
                    gGhostFullTransp = 0;
                    transpReset = 1;
#if PRACTICE_ENABLE_SETTINGS
                    settings_mark_dirty();
#endif
                }
            }
#endif
            if (!transpReset && sPage == PAGE_SUBMENU) {
                reset_category(sActiveCategory);
            } else if (!transpReset) {
                const SubItem *pi;
                s32 pn;
                page_list(sPage, &pi, &pn);
                reset_list(pi, pn);
            }
#if PRACTICE_ENABLE_SETTINGS
            settings_mark_dirty();
#endif
            menu_sfx(SOUND_MENU_PAUSE);
        }
    } else if ((d & Z_TRIG)
               && (sPage == PAGE_MARIO || sPage == PAGE_STARCOL
                   || sPage == PAGE_COINS || sPage == PAGE_COIN_Y
                   || sPage == PAGE_COIN_B || sPage == PAGE_COIN_R
                   || sPage == PAGE_EMBLEM)) {
        if (++sZHold == ZHOLD_FRAMES) {
#if PRACTICE_ENABLE_MARIO_COLORS
            if (sPage == PAGE_MARIO)        mario_colors_reset();
#endif
#if PRACTICE_ENABLE_CAP_EMBLEM
            /* MARIO preset Z-hold also restores the cap emblem to the vanilla
               white "M"; the ALPHA page resets just the emblem as before. */
            if (sPage == PAGE_MARIO || sPage == PAGE_EMBLEM) cap_emblem_reset();
#endif
#if PRACTICE_ENABLE_MISC_COLORS
            if (sPage == PAGE_STARCOL)      misc_colors_reset_star();
            if (sPage == PAGE_COINS)        misc_colors_reset_coins_all();
            if (sPage == PAGE_COIN_Y)       misc_colors_reset_coin_y();
            if (sPage == PAGE_COIN_B)       misc_colors_reset_coin_b();
            if (sPage == PAGE_COIN_R)       misc_colors_reset_coin_r();
#endif
            menu_sfx(SOUND_MENU_PAUSE);
#if PRACTICE_ENABLE_SETTINGS
            settings_mark_dirty();
#endif
        }
    } else {
        sZHold = 0;
    }

    build_vis_list();

    /* DPAD Up/Down navigation (tap + hold-repeat) */
    if (sNavStepU && sVisCount > 0) sub_move(-1);
    if (sNavStepD && sVisCount > 0) sub_move(1);

    if (sVisCount == 0) return;
    cur = sVisList[sSubCursor];

    /* A does what the row offers: open a page, run an action, switch or go to the
       next value. Right opens a page too, as its arrow says. */
    if ((p & A_BUTTON) || ((p & R_JPAD) && cur->stype == STYPE_LABEL)) {
        /* enterPage with no var = always enter (CUSTOMIZE children); with a var =
           enter only when the cycle sits on enterVal (e.g. DISPLAY=ACTIONS). */
        if (cur->enterPage != 0 && (cur->var == NULL || *cur->var == cur->enterVal)) {
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
#if PRACTICE_ENABLE_VALUES
            /* VALUES > CUSTOM > SLOT n: tell the editor which slot before opening
               (the slot index 0..4 is carried in the item's enterVal field). */
            if (cur->enterPage == PAGE_VALUES_CUSTOM) values_custom_enter(cur->enterVal);
#endif
#if PRACTICE_ENABLE_HUD_REPOSITION
            if (cur->enterPage == PAGE_HUD_EDIT) hud_repos_open();
#endif
            enter_sub_page(cur->enterPage);
            return;
        }
        if (cur->stype == STYPE_ACTION) {
            /* what cannot be undone asks once more */
            if (action_asks(cur) && sConfirm != cur) {
                sConfirm = cur;
                menu_sfx(SOUND_MENU_CHANGE_SELECT);
            } else {
                sConfirm = NULL;
                if (cur->action) cur->action();
            }
        } else if ((cur->stype == STYPE_CYCLE || cur->stype == STYPE_TOGGLE)
                   && *cur->var != 0
                   && sPage == PAGE_SUBMENU && sActiveCategory == CAT_SAVE) {
            /* save file states: A applies the shown one again */
            cur->onChange();
            menu_sfx(SOUND_MENU_CHANGE_SELECT);
        } else if (cur->stype == STYPE_CYCLE || cur->stype == STYPE_TOGGLE) {
            sub_activate(cur);
        }
        sf_applied_feedback();
    }

    /* D-pad Left/Right: one value per press; numbers go on while held, faster
       after a while */
    if (cur->stype == STYPE_INT) {
        if (sNavStepL || sNavStepR) {
            s32 step = (sNavFrames < 30) ? 1 : (sNavFrames < 75) ? 5 : 10;
            sub_int_change(cur, sNavStepR ? step : -step);
        }
    } else if (cur->stype == STYPE_TOGGLE || cur->stype == STYPE_CYCLE) {
        if (p & R_JPAD)      sub_activate(cur);
        else if (p & L_JPAD) sub_cycle_back(cur);
    }

    /* The C buttons do the same. */
    if ((p & R_CBUTTONS) && cur->stype != STYPE_ACTION) {
        if (cur->stype == STYPE_INT)
            sub_int_change(cur, 1);
        else
            sub_activate(cur);
        menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        sHoldDir = 1; sHoldFrames = 0;
    }
    /* C-Left: cycle back or INT decrease */
    if ((p & L_CBUTTONS) && cur->stype != STYPE_ACTION) {
        if (cur->stype == STYPE_INT)
            sub_int_change(cur, -1);
        else
            sub_cycle_back(cur);
        menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        sHoldDir = -1; sHoldFrames = 0;
    }

    /* DX: C-Up / C-Down step numbers by 10 */
    if (cur->stype == STYPE_INT && (p & (U_CBUTTONS | D_CBUTTONS))) {
        sHoldDir = (p & U_CBUTTONS) ? 10 : -10;
        sHoldFrames = 0;
        sub_int_change(cur, sHoldDir);
        menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
    }

    /* Hold-repeat for INT items */
    if (cur->stype == STYPE_INT) {
        if ((d & R_CBUTTONS) && sHoldDir == 1) {
            sHoldFrames++;
            if (sHoldFrames >= HOLD_DELAY && (sHoldFrames - HOLD_DELAY) % HOLD_REPEAT == 0)
                sub_int_change(cur, 1);
        } else if ((d & L_CBUTTONS) && sHoldDir == -1) {
            sHoldFrames++;
            if (sHoldFrames >= HOLD_DELAY && (sHoldFrames - HOLD_DELAY) % HOLD_REPEAT == 0)
                sub_int_change(cur, -1);
        } else if (((d & U_CBUTTONS) && sHoldDir == 10)
                   || ((d & D_CBUTTONS) && sHoldDir == -10)) {
            sHoldFrames++;
            if (sHoldFrames >= HOLD_DELAY && (sHoldFrames - HOLD_DELAY) % HOLD_REPEAT == 0)
                sub_int_change(cur, sHoldDir);
        } else {
            sHoldDir = 0; sHoldFrames = 0;
        }
    } else {
        sHoldDir = 0; sHoldFrames = 0;
    }
}

/* ---------------------------------------------------------------------------
   DPAD navigation with tap + hold-to-repeat
   --------------------------------------------------------------------------- */
static s32 nav_eval(u16 mask) {
    u16 p = gPlayer1Controller->buttonPressed;
    u16 d = gPlayer1Controller->buttonDown;
    if (p & mask) { sNavActive = mask; sNavFrames = 0; return 1; }
    if ((d & mask) && sNavActive == mask) {
        sNavFrames++;
        if (sNavFrames >= NAV_DELAY && ((sNavFrames - NAV_DELAY) % NAV_REPEAT) == 0)
            return 1;
    }
    return 0;
}

static void compute_nav(void) {
    u16 d = gPlayer1Controller->buttonDown;
    if (sNavActive != 0 && !(d & sNavActive)) { sNavActive = 0; sNavFrames = 0; }
    sNavStepU = nav_eval(U_JPAD);
    sNavStepD = nav_eval(D_JPAD);
    sNavStepL = nav_eval(L_JPAD);
    sNavStepR = nav_eval(R_JPAD);
}

/* ---------------------------------------------------------------------------
   Categories update
   --------------------------------------------------------------------------- */
static void update_categories(void) {
    u16 p = gPlayer1Controller->buttonPressed;
#if PRACTICE_ENABLE_SETTINGS
    u16 d = gPlayer1Controller->buttonDown;

    /* Z held ~0.5 s on the MAIN MENU = reset EVERYTHING to the boot defaults
       (= the PRESETS "VANILLA"/RESET load): all HUD/toggles off, cap emblem back
       to the vanilla M, and the ghost system to its defaults (GHOSTS off, RECORD
       off, RACE RENDER FULL, GHOST SOUNDS PITCH, CONNECTION EMU). */
    if (d & Z_TRIG) {
        if (++sZHold == ZHOLD_FRAMES) {
            settings_apply_defaults();
            gPresetOn = 0;
            savefile_own_back();
            settings_mark_dirty();
            menu_sfx(SOUND_MENU_PAUSE);
        }
    } else {
        sZHold = 0;
    }
#endif

    /* wrap: up past the top jumps to the bottom and vice versa */
    if (sNavStepU) { sCatCursor = (sCatCursor > 0) ? sCatCursor - 1 : N_CATS - 1; menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE); }
    if (sNavStepD) { sCatCursor = (sCatCursor < N_CATS - 1) ? sCatCursor + 1 : 0; menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE); }

    /* keep cursor inside the visible window */
    if (sCatCursor < sCatScroll) sCatScroll = sCatCursor;
    if (sCatCursor >= sCatScroll + ROWS_VIS) sCatScroll = sCatCursor - ROWS_VIS + 1;
    if (gPgfxStyle != PGFX_STYLE_SM64) sCatScroll = 0;

    if (p & (A_BUTTON | R_JPAD)) {
        sNavActive      = 0;
        sActiveCategory = sCatCursor;
        sSubCursor      = 0;
        sSubScrollOff   = 0;
        sHoldDir        = 0;
        sHoldFrames     = 0;
        sNavDepth       = 0;
        sPage           = PAGE_SUBMENU;
        menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
    }
}

/* Execute the current CUSTOM target (sCust*), reproducing its captured camera. */
static void cust_do_warp(void) {
    if (gPracticeScenario == PRACTICE_SCENARIO_LAKITU_SKIP) {
        savefile_lakitu_restore(); gNeverEnteredCastle = FALSE;
        practice_lakitu_skip_teardown();   /* BUG2: drop the cam pin / freeze before scenario=NONE */
    }
    gPracticeScenario   = PRACTICE_SCENARIO_NONE;
    gPracticeEntryOther = 1;   /* CUSTOM warp -> NOT ghost-recordable */
    /* Crash guard: a launch/painting star-collect spawn node (e.g. HMC OUT) drops Mario
       into the course-complete SAVE screen, which indexes the course/act name tables by
       gLastCompletedCourseNum and does 1<<(gLastCompletedStarNum-1). Stale/zero values
       (cold warp from the list) read out of bounds -> crash. Clamp to a valid range. */
    if (gLastCompletedCourseNum < 1 || gLastCompletedCourseNum > 15) gLastCompletedCourseNum = 5;
    if (gLastCompletedStarNum   < 1 || gLastCompletedStarNum   > 7)  gLastCompletedStarNum   = 1;
    gGotFileCoinHiScore = 0;
    practice_request_levelsel_warp(sCustLevel, sCustArea, sCustNode, sCustArg);
    if (sCustHasCam) {
        practice_arm_custom_cam(sCustLevel, sCustArea);   /* frame-0 camera restore */
    }
    practice_menu_close();
}

/* ---------------------------------------------------------------------------
   Level select update
   --------------------------------------------------------------------------- */
static void update_levelsel(void) {
    u16 p = gPlayer1Controller->buttonPressed;
    u16 d = gPlayer1Controller->buttonDown;
    s32 idx;

    lvl_fix_cursor();

    /* DPAD navigation (tap + hold-repeat), row-major 2-column grid with scroll.
       Up/Down wrap: past the top row jumps to the last row and vice versa. */
    if (sNavStepU) { sLvlRow = (sLvlRow > 0) ? sLvlRow - 1 : LVL_ROWS_TOTAL - 1; menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE); }
    if (sNavStepD) { sLvlRow = ((sLvlRow + 1) * LVL_COLS < N_SEL) ? sLvlRow + 1 : 0; menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE); }
    /* Left/Right wrap between the two columns: left at col 0 jumps to col 1 (if
       that cell exists on this row) and vice versa. With one column they move a
       page. */
    if (LVL_COLS == 1) {
        s32 old = sLvlRow;
        if (sNavStepL) sLvlRow = (sLvlRow > LVL_VIS) ? sLvlRow - LVL_VIS : 0;
        if (sNavStepR) sLvlRow = (sLvlRow + LVL_VIS < N_SEL) ? sLvlRow + LVL_VIS : N_SEL - 1;
        if (sLvlRow != old) menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
    }
    if (LVL_COLS == 2 && sNavStepL) {
        s32 old = sLvlCol;
        if (sLvlCol == 1) sLvlCol = 0;
        else if ((sLvlRow * LVL_COLS + 1) < N_SEL) sLvlCol = 1;   /* wrap to col 1 */
        if (sLvlCol != old) menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
    }
    if (LVL_COLS == 2 && sNavStepR) {
        s32 old = sLvlCol;
        if (sLvlCol == 0 && (sLvlRow * LVL_COLS + 1) < N_SEL) sLvlCol = 1;
        else sLvlCol = 0;                                        /* wrap to col 0 */
        if (sLvlCol != old) menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
    }

    /* clamp onto a valid cell (last row may have only the left column) */
    if (sLvlRow * LVL_COLS + sLvlCol >= N_SEL) sLvlCol = 0;

    /* keep the cursor row within the visible window */
    if (sLvlRow < sLvlScroll) sLvlScroll = sLvlRow;
    if (sLvlRow >= sLvlScroll + LVL_VIS) sLvlScroll = sLvlRow - LVL_VIS + 1;

    idx = lvl_index();

    /* CUSTOM: hold Z to copy the current location + how it was entered. */
    if (idx == LVL_CUSTOM_IDX && (d & Z_TRIG)) {
        sCustLevel = gCurrLevelNum;
        sCustArea  = gCurrAreaIndex;
        sCustNode  = (gPracticeEntryNode >= 0) ? (s16) gPracticeEntryNode : WARP_NODE_0A;
        sCustArg   = (s16) gPracticeEntryArg;
        sCustValid = 1;
        sCustHasCam = 1;
        cam_snapshot_save(&gCustomCam);   /* capture the live (correct) camera state */
    }

    if (p & A_BUTTON) {
        /* Warp is deferred to practice_main_update (runs inside
           play_mode_normal AFTER warp_area); triggering it here would set
           sWarpDest before warp_area and corrupt the warp. */
        if (idx == LVL_OTHER_IDX) {
            sOthCursor = 0;
            sOthScroll = 0;
            sPage = PAGE_LEVELSEL_OTH;
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
            return;
        }
        if (idx == LVL_CUSTOM_IDX) {
            if (sCustValid) cust_do_warp();
        } else if (idx < N_LEVELS) {
            if (gPracticeScenario == PRACTICE_SCENARIO_LAKITU_SKIP) {
                savefile_lakitu_restore(); gNeverEnteredCastle = FALSE;
                practice_lakitu_skip_teardown();   /* BUG2: drop the cam pin / freeze before scenario=NONE */
            }
            gPracticeScenario = PRACTICE_SCENARIO_NONE;       /* leaving any scenario */
            gPracticeEntryOther = 0;   /* STAGE-SELECT warp -> ghost recordable (the
                                          castle entries are filtered by level in
                                          ghost.c, so leave the flag clear here) */
            practice_request_levelsel_warp(sLevels[idx].levelNum, sLevels[idx].area,
                                           sLevels[idx].node, sLevels[idx].arg);
            practice_menu_close();
        }
    }
}

/* ---------------------------------------------------------------------------
   Menu look: dark panel, light bar + the game's star on the chosen row, thin
   scroll bar on the right, one help line at the bottom.
   --------------------------------------------------------------------------- */
#define PANEL_X   6
#define PANEL_W   308
#define FOOT_Y    16
#define ROW_X     30   /* names start here, the star sits left of them */

/* bar + star; x0/w = bar, y = text row */
static void menu_cursor(s32 x0, s32 w, s32 y) {
    s32 top = (gPgfxStyle == PGFX_STYLE_SM64) ? 224 - y : PGFX_SY(y) - 4;
    pgfx_box(x0, top - 1, w, 18, 255, 255, 255, 50);
    pgfx_star(x0 + 1, top);
}

static void menu_scrollbar(s32 first, s32 vis, s32 total, s32 yTop, s32 step) {
    s32 top = PGFX_SY(yTop), h = (vis - 1) * step + PGFX_CH, bh, by;
    if (total <= vis) return;
    bh = h * vis / total;
    by = (h - bh) * first / (total - vis);
    pgfx_box(309, top, 2, h, 255, 255, 255, 40);
    pgfx_box(309, top + by, 2, bh, 255, 255, 255, 200);
}

static void menu_footer(const char *s) {
    if (pgfx_strw(s) <= MX_RIGHT - MX_LEFT) pgfx_str(MX_LEFT, FOOT_Y, s);
}

/* ---------------------------------------------------------------------------
   OTHER warps page (single column, scrolls)
   --------------------------------------------------------------------------- */
static s32 item_y(s32 idx_in_view);   /* defined in the render helpers below */

static void update_levelsel_other(void) {
    u16 p = gPlayer1Controller->buttonPressed;

    if (sNavStepU) { sOthCursor = (sOthCursor > 0) ? sOthCursor - 1 : N_OTHER - 1; menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE); }
    if (sNavStepD) { sOthCursor = (sOthCursor < N_OTHER - 1) ? sOthCursor + 1 : 0; menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE); }
    if (sOthCursor < sOthScroll) sOthScroll = sOthCursor;
    if (sOthCursor >= sOthScroll + ROWS_VIS) sOthScroll = sOthCursor - ROWS_VIS + 1;

    if (p & A_BUTTON) {
        const LvlEntry *e = &sLevelsOther[sOthCursor];
        /* leaving an active Lakitu-skip scenario for a different warp -> put the
           player's real save back first */
        if (gPracticeScenario == PRACTICE_SCENARIO_LAKITU_SKIP
            && e->scenario != PRACTICE_SCENARIO_LAKITU_SKIP) {
            savefile_lakitu_restore();
            gNeverEnteredCastle = FALSE;
            practice_lakitu_skip_teardown();   /* BUG2: drop the cam pin / freeze before scenario changes */
        }
        if (gPracticeScenario == PRACTICE_SCENARIO_15HMC
            && e->scenario != PRACTICE_SCENARIO_15HMC) {
            savefile_15hmc_restore();        /* leaving the 15-star override */
        }
        gPracticeSkipActSel = e->noActSel;
        gPracticeScenario   = e->scenario;   /* arm WDW-town / Lakitu-skip / 15HMC */
        if (e->scenario == PRACTICE_SCENARIO_LAKITU_SKIP) {
            savefile_lakitu_apply();         /* blank save -> moat filled + intro Lakitu */
            gNeverEnteredCastle = TRUE;      /* intro Lakitu spawns + waits on the bridge */
            gPracticeLakituArm  = 1;         /* show DIALOG_033 once Mario has spawned */
        }
        if (e->scenario == PRACTICE_SCENARIO_15HMC) {
            savefile_15hmc_apply();          /* 15-star save + MIPS 15 (temp) */
        }
        gPracticeEntryOther = 1;   /* OTHER (sub-area) warp -> block ghost recording */
        practice_request_levelsel_warp(e->levelNum, e->area, e->node, e->arg);
        practice_menu_close();
    }
}

static void render_levelsel_other(void) {
    s32 i, y;
    for (i = sOthScroll; i < N_OTHER && (i - sOthScroll) < ROWS_VIS; i++) {
        y = item_y(i - sOthScroll);
        if (y < 20) break;
        if (i == sOthCursor) menu_cursor(PANEL_X, PANEL_W, y);
        pgfx_str(ROW_X, y, sLevelsOther[i].name);
    }
    menu_scrollbar(sOthScroll, ROWS_VIS, N_OTHER, MY_ITEMS, MY_STEP);
}

/* ---------------------------------------------------------------------------
   GHOSTS > LOAD GHOST: dynamic SD ghost browser. 3 depths:
     0 = levels that have ghosts (dynamic),
     1 = star variations for the picked level (grabbed-star set),
     2 = the times for that variation (sorted; C-Left/Right cycles the sort).
   A drills down / loads + warps; B goes up a depth (main B-back). Everything is
   read from each .uhg's HEADER (region-filtered to this ROM); the G####.UHG
   filename is just a unique id.
   --------------------------------------------------------------------------- */
#if PRACTICE_ENABLE_GHOSTS
/* Browse-list capacity. The online LIST_RESULT now streams in chunked (header + DATA
   pulls, like a download) so the 8 KiB single-packet limit no longer caps us — the
   ceiling is just this array, which lives in fixed Expansion-RAM (see below). Keep in
   lock-step with BROWSE_CAP in the daemon's bridge.rs. */
#define GHOST_BROWSE_MAX 512
typedef struct {
    char name[13];   /* SD filename (local browser); unused for ONLINE */
    u8 level; u8 stars; u16 time; u8 method;
    u8 sub;          /* 1 = lives in a per-level subfolder (<DIR>/<ABBR>/), 0 = flat */
    char player[16]; /* ONLINE: uploader's name */
    u32 id;          /* ONLINE: DB ghost id (for download) */
} GBrowse;
/* The browse arrays (sGB[] + sGBview[]) live in the free Expansion-RAM gap between the
   race-record buffers (end 0x804DE000) and GHOST_GROUP0_COPY (0x80500000) — neither is
   live while the menu browser is open, so this 168 KB gap is ours. Holding them here
   (not in the practice .noload BSS) keeps that segment clear of the fixed race buffers
   at GHOST_RACEREC_BASE AND lets the list grow past the old 64 cap. sGB = 512*40 = 20 KB,
   sGBview = 512*4 = 2 KB -> ends 0x804E3800, well under 0x80500000. */
#define sGB     ((GBrowse *) GHOST_BROWSE_BASE)
#define sGBview ((s32 *) (GHOST_BROWSE_BASE + GHOST_BROWSE_MAX * sizeof(GBrowse)))
static s32 sGBn = 0;
static s32 sGBdepth = 0;                 /* 0=level 1=variation 2=times 3=REPLAY/RACE pick */
static s32 sGBpick = 0;                  /* M4.2 depth-3 cursor: 0=REPLAY 1=RACE */
static s32 sGBpickStick = 0;             /* analog-stick edge state for the picker */
static s32 sGBState = 0;                 /* EMU async: 0 ready, 1 LIST-wait, 2 LOAD-wait */
static char sGBLoadName[20];             /* EMU: "<ABBR>/G####.UHG" being loaded (depth-2 pick) */
static s32 sGBDelHold = 0;               /* Z+C-Down hold frames to delete a ghost */
static s32 sGBcur = 0, sGBscr = 0;
static s32 sGBselLevel = 0, sGBselStars = 0;
static s32 sGBsort = 0;                   /* 0=best 1=worst 2=newest */
static s32 sGBNameFocus = 0;              /* (kept inert: own-profile -> no name focus) */
static u32 sGBDelId = 0;                   /* P5b: id of the ghost being deleted */
/* ONLINE browse scope: GLOBAL = the whole DB (best per player, 3%-spaced), the default
   the browser opens in; PROFILE = one player's own ghosts (C-Down = you, C-Up = the hovered
   player). sGBProfName holds whose profile while in PROFILE scope. */
static s32  sGBScope = GO_SCOPE_GLOBAL;
static char sGBProfName[16];
/* ONLINE own-profile lazy browse: the daemon sends only the current view. The tiny
   distinct-sets — the stages the account has (depth 0) and the star-sets for one stage
   (depth 1) — live in the same fixed Expansion-RAM gap, just past sGBview[]; the big
   per-star TIMES array stays sGB[] and is cleared (sGBn=0) when B leaves depth 2. Each
   entry is { u8 value, u16 count }. GB_OL_MAX 64 >> 27 stages / 14 star-sets. Layout
   (base = end of sGBview[] = GHOST_BROWSE_BASE + GHOST_BROWSE_MAX*(40+4) = +0x5800):
     +0x000 stage levels[64] +0x080 stage counts[64]
     +0x100 star masks[64] +0x180 star counts[64] -> ends +0x5A00, far below copy. */
#define GB_OL_MAX   64
#define GB_OL_BASE  (GHOST_BROWSE_BASE + GHOST_BROWSE_MAX * (sizeof(GBrowse) + sizeof(s32)))
typedef char ghost_browse_region_check[(GB_OL_BASE + 0x180 + GB_OL_MAX * 2 <= PET_POOL) ? 1 : -1];
#define sOlStageLvl ((u8  *)(GB_OL_BASE + 0x000))
#define sOlStageCnt ((u16 *)(GB_OL_BASE + 0x080))
#define sOlStarMask ((u8  *)(GB_OL_BASE + 0x100))
#define sOlStarCnt  ((u16 *)(GB_OL_BASE + 0x180))
static s32 sOlStageN = 0;                 /* # distinct stages (depth 0) */
static s32 sOlStarN  = 0;                 /* # distinct star-sets (depth 1) */
static s32 sOlMode   = 0;                 /* GO_BROWSE_* the pending LIST is for */
/* sGBview[] is a fixed-RAM macro (see GHOST_BROWSE_BASE near the GBrowse struct). */
static s32 sGBviewN = 0;
static void gb_var_name(s16 level, u8 stars, char *out);   /* fwd: used by scroll clamp */

/* canonical level order for the level grid (like STAGE SELECT): 15 main courses,
   then Bowser stages + fights, then the bonus/secret stages. */
static const u8 sGBLevelOrder[] = {
    LEVEL_BOB, LEVEL_WF, LEVEL_JRB, LEVEL_CCM, LEVEL_BBH, LEVEL_HMC, LEVEL_LLL,
    LEVEL_SSL, LEVEL_DDD, LEVEL_SL, LEVEL_WDW, LEVEL_TTM, LEVEL_THI, LEVEL_TTC, LEVEL_RR,
    LEVEL_BITDW, LEVEL_BOWSER_1, LEVEL_BITFS, LEVEL_BOWSER_2, LEVEL_BITS, LEVEL_BOWSER_3,
    LEVEL_PSS, LEVEL_COTMC, LEVEL_VCUTM, LEVEL_SA, LEVEL_TOTWC, LEVEL_WMOTR
};
#define GB_LEVEL_ORDER_N ((s32)(sizeof(sGBLevelOrder) / sizeof(sGBLevelOrder[0])))

/* DB courseId (1..24, = decomp COURSE_* / DB seed) -> LEVEL_* id, so the ONLINE
   browser groups DB ghosts into the same level grid as the SD browser. Index 0
   unused. Order matches levels/course_defines.h + the API seed. */
static const u8 sGBCourseToLevel[] = {
    0,
    LEVEL_BOB, LEVEL_WF, LEVEL_JRB, LEVEL_CCM, LEVEL_BBH, LEVEL_HMC, LEVEL_LLL,
    LEVEL_SSL, LEVEL_DDD, LEVEL_SL, LEVEL_WDW, LEVEL_TTM, LEVEL_THI, LEVEL_TTC, LEVEL_RR,
    LEVEL_BITDW, LEVEL_BITFS, LEVEL_BITS, LEVEL_PSS, LEVEL_COTMC, LEVEL_TOTWC,
    LEVEL_VCUTM, LEVEL_WMOTR, LEVEL_SA
};
#define GB_COURSE_MAX 24
static u8 gb_course_to_level(u8 c) {
    return (c >= 1 && c <= GB_COURSE_MAX) ? sGBCourseToLevel[c] : 0;
}

static s32 gb_name_num(const char *nm) {
    s32 n = 0, k;
    if (nm[0] != 'G') return 0;
    for (k = 1; k <= 4 && nm[k] >= '0' && nm[k] <= '9'; k++) n = n * 10 + (nm[k] - '0');
    return n;
}

/* Star-variation sort key (browse depth 1). Ordering the player asked for:
   first the six plain act stars 1..6 (no 100-coin), THEN the "X + 100-coin"
   combos 1+100..6+100, and finally the Bowser pipe variants. Gaps just collapse
   because only present variations are listed. `stars` bitmask: bit0-5 = acts 1-6,
   bit6 = 100-coin, bit7 = pipe. A run carries one act bit (its grabbed star), so
   the lowest set act bit is the act number. */
static s32 gb_stars_sortkey(u8 stars) {
    s32 act = 0, b;
    for (b = 0; b < 6; b++) { if (stars & (1 << b)) { act = b + 1; break; } }
    if (stars & 0x80) return 200 + act;   /* pipe (Bowser) — last */
    if (stars & 0x40) return 100 + act;   /* X + 100-coin group */
    return act;                           /* plain act star 1..6 — first */
}

/* Scan ONE ghost directory (absolute path) and append its valid, current-region
   .uhg files to sGB[] with the given `sub` flag (1 = a per-level subfolder, 0 = the
   flat region root for legacy ghosts). Reuses gGhostPlayback as the dir-list scratch
   (headers read into a stack var, so re-listing per folder is safe). */
static void gb_scan_dir(const char *dirAbs, u8 sub) {
    GfsEntry *dir = (GfsEntry *) gGhostPlayback;
    s32 cap = (s32) (GHOST_PLAYBACK_CAP / sizeof(GfsEntry));
    s32 total = 0, i, k;
    if (cap > 512) cap = 512;
    if (gfs_list_dir(dirAbs, dir, cap, &total) != GFS_OK) return;
    for (i = 0; i < total && sGBn < GHOST_BROWSE_MAX; i++) {
        GfsEntry *e = &dir[i];
        char path[40];
        GhostHeader h;
        u32 hl = 0;
        const char *q; char *nm;
        if (e->isDir) continue;
        k = 0;
        for (q = dirAbs; *q; q++) path[k++] = *q;
        path[k++] = '/';
        for (nm = e->name; *nm; nm++) path[k++] = *nm;
        path[k] = '\0';
        if (gfs_read_head(path, &h, (u32) sizeof(h), &hl) != GFS_OK || hl < sizeof(h)) continue;
        if (h.magic != GHOST_MAGIC || h.ver != GHOST_FMT_VER || h.region != GHOST_REGION) continue;
        k = 0;
        for (nm = e->name; *nm && k < 12; nm++) sGB[sGBn].name[k++] = *nm;
        sGB[sGBn].name[k] = '\0';
        sGB[sGBn].level  = h.level;
        sGB[sGBn].stars  = (u8) h.stars;
        sGB[sGBn].time   = h.timeFrames;
        sGB[sGBn].method = h.method;
        sGB[sGBn].sub    = sub;
        sGBn++;
    }
}

/* SD-relative name for browser entry gi: "<ABBR>/G####.UHG" in a per-level subfolder,
   else "G####.UHG". The ghost_file_ / ghost_mbx_ helpers prepend the region dir.
   out must be >= 20 bytes. */
static void gb_relname(char *out, s32 gi) {
    s32 k = 0; const char *q; char *nm;
    if (sGB[gi].sub) {
        for (q = ghost_level_abbr((s16) sGB[gi].level); *q; q++) out[k++] = *q;
        out[k++] = '/';
    }
    for (nm = sGB[gi].name; *nm; nm++) out[k++] = *nm;
    out[k] = '\0';
}

static void ghost_browse_open(void) {
    sGBn = 0; sGBdepth = 0; sGBcur = 0; sGBscr = 0; sGBsort = 0;
    sGBState = 0;
    sGBNameFocus = 0;
    sOlStageN = 0; sOlStarN = 0;
    /* ONLINE: opens in GLOBAL scope (the whole DB, best per player, 3%-spaced), loaded
       lazily. First ask the daemon which STAGES have ghosts (async — parsed in
       update_ghost_browse on GO_LS_READY). Stars + times load on drill-down; C-Down/C-Up
       switch to PROFILE scope. Overrides SD/EMU. */
    if (gGhostOnline) {
        sGBScope = GO_SCOPE_GLOBAL;
        sGBProfName[0] = '\0';
        ghost_online_browse_begin((u8) GHOST_REGION, GO_BROWSE_STAGES, 0, 0, GO_SCOPE_GLOBAL, NULL);
        sOlMode  = GO_BROWSE_STAGES;
        sGBState = 3;
        sPage = PAGE_GHOST_BROWSE;
        return;
    }
    /* EMU: ask the PJ64 plugin to list the region dir (async — update_ghost_browse
       polls + fills sGB[] when DONE). */
    if (gGhostBackend == GHOST_BACKEND_EMU) {
        ghost_mbx_submit(GMBX_CMD_LIST, 0u, 0u);
        sGBState = 1;
        sPage = PAGE_GHOST_BROWSE;
        return;
    }
    /* Local SD browser: gather legacy flat ghosts in the region root, then recurse
       each per-level subfolder (WF, BOB, …). Grouping is by HEADER as before, so the
       folder layout is purely on-disk organisation. */
    if (gfs_mount() == GFS_OK) {
        s32 oi;
        gb_scan_dir(GHOST_DIR_ABS, 0);
        for (oi = 0; oi < GB_LEVEL_ORDER_N && sGBn < GHOST_BROWSE_MAX; oi++) {
            char dirp[20];
            const char *abbr = ghost_level_abbr(sGBLevelOrder[oi]);
            const char *q; s32 k = 0;
            for (q = GHOST_DIR_ABS "/"; *q; q++) dirp[k++] = *q;
            for (q = abbr; *q; q++) dirp[k++] = *q;
            dirp[k] = '\0';
            gb_scan_dir(dirp, 1);
        }
    }
    sPage = PAGE_GHOST_BROWSE;
}

/* rebuild the list shown at the current depth (unique levels / unique star sets /
   sorted matching ghost indices) */
static void gb_build_view(void) {
    s32 i, j;
    sGBviewN = 0;
    if (sGBdepth == 0) {
        s32 oi;
        /* ONLINE: the daemon already sent the distinct stages this account has
           (sOlStageLvl); LOCAL: derive them from the flat sGB[]. Either way, order them
           like STAGE SELECT (canonical sGBLevelOrder, then any stragglers). */
        if (gGhostOnline) {
            for (oi = 0; oi < GB_LEVEL_ORDER_N && sGBviewN < GHOST_BROWSE_MAX; oi++)
                for (i = 0; i < sOlStageN; i++)
                    if (sOlStageLvl[i] == sGBLevelOrder[oi]) { sGBview[sGBviewN++] = sOlStageLvl[i]; break; }
            for (i = 0; i < sOlStageN && sGBviewN < GHOST_BROWSE_MAX; i++) {
                s32 seen = 0;
                for (j = 0; j < sGBviewN; j++) if (sGBview[j] == sOlStageLvl[i]) { seen = 1; break; }
                if (!seen) sGBview[sGBviewN++] = sOlStageLvl[i];
            }
        } else {
            for (oi = 0; oi < GB_LEVEL_ORDER_N && sGBviewN < GHOST_BROWSE_MAX; oi++) {
                for (i = 0; i < sGBn; i++)
                    if (sGB[i].level == sGBLevelOrder[oi]) { sGBview[sGBviewN++] = sGBLevelOrder[oi]; break; }
            }
            for (i = 0; i < sGBn && sGBviewN < GHOST_BROWSE_MAX; i++) {
                s32 seen = 0;
                for (j = 0; j < sGBviewN; j++) if (sGBview[j] == sGB[i].level) { seen = 1; break; }
                if (!seen) sGBview[sGBviewN++] = sGB[i].level;
            }
        }
    } else if (sGBdepth == 1) {
        /* ONLINE: the daemon sent the distinct star-sets for sGBselLevel (sOlStarMask);
           LOCAL: derive them from sGB[]. */
        if (gGhostOnline) {
            for (i = 0; i < sOlStarN && sGBviewN < GHOST_BROWSE_MAX; i++)
                sGBview[sGBviewN++] = sOlStarMask[i];
        } else {
            for (i = 0; i < sGBn && sGBviewN < GHOST_BROWSE_MAX; i++) {
                if (sGB[i].level != sGBselLevel) continue;
                {
                    s32 seen = 0;
                    for (j = 0; j < sGBviewN; j++) if (sGBview[j] == sGB[i].stars) { seen = 1; break; }
                    if (!seen) sGBview[sGBviewN++] = sGB[i].stars;
                }
            }
        }
        for (i = 1; i < sGBviewN; i++) {        /* insertion sort: 1..6, then X+100, then pipe */
            s32 v = sGBview[i];
            s32 vk = gb_stars_sortkey((u8) v);
            j = i - 1;
            while (j >= 0 && gb_stars_sortkey((u8) sGBview[j]) > vk) {
                sGBview[j + 1] = sGBview[j];
                j--;
            }
            sGBview[j + 1] = v;
        }
    } else {
        /* ONLINE: sGB[] already holds EXACTLY this star's times (loaded on drill-down),
           so list them all; LOCAL: filter the flat sGB[] by the picked level + star. */
        if (gGhostOnline) {
            for (i = 0; i < sGBn && sGBviewN < GHOST_BROWSE_MAX; i++) sGBview[sGBviewN++] = i;
        } else {
            for (i = 0; i < sGBn && sGBviewN < GHOST_BROWSE_MAX; i++)
                if (sGB[i].level == sGBselLevel && sGB[i].stars == sGBselStars)
                    sGBview[sGBviewN++] = i;
        }
        for (i = 1; i < sGBviewN; i++) {        /* insertion sort by mode */
            s32 v = sGBview[i];
            j = i - 1;
            while (j >= 0) {
                s32 a = sGBview[j], swap;
                if (sGBsort == 0)      swap = (sGB[a].time > sGB[v].time);   /* best first */
                else if (sGBsort == 1) swap = (sGB[a].time < sGB[v].time);   /* worst first */
                else if (gGhostOnline) swap = (sGB[a].id < sGB[v].id);       /* newest: higher DB id */
                else swap = (gb_name_num(sGB[a].name) < gb_name_num(sGB[v].name)); /* newest: filename */
                if (!swap) break;
                sGBview[j + 1] = sGBview[j];
                j--;
            }
            sGBview[j + 1] = v;
        }
    }
    if (sGBcur >= sGBviewN) sGBcur = (sGBviewN > 0) ? sGBviewN - 1 : 0;
    if (sGBdepth == 0) {                 /* scroll by grid row (2 cols) */
        s32 row = sGBcur / 2;
        if (row < sGBscr) sGBscr = row;
        if (row >= sGBscr + LVL_VIS) sGBscr = row - LVL_VIS + 1;
    } else if (sGBdepth == 1) {          /* variations: variable height (1-2 lines) */
        if (sGBcur < sGBscr) sGBscr = sGBcur;
        while (sGBscr < sGBcur) {        /* scroll down until the cursor row fits */
            s32 cy = MY_ITEMS, fits = 0;
            for (i = sGBscr; i < sGBviewN; i++) {
                char nm[64];
                s32 nl;
                gb_var_name(sGBselLevel, (u8) sGBview[i], nm);
                nl = gb_name_lines(nm);
                if (cy - (nl - 1) * GB_VLINE_H < 24) break;   /* no room -> not fit */
                if (i == sGBcur) { fits = 1; break; }
                cy -= nl * GB_VLINE_H + GB_VAR_GAP;
            }
            if (fits) break;
            sGBscr++;
        }
    } else {                             /* times: scroll by item */
        if (sGBcur < sGBscr) sGBscr = sGBcur;
        if (sGBcur >= sGBscr + ROWS_VIS) sGBscr = sGBcur - ROWS_VIS + 1;
    }
}

/* frames@30fps -> "M:SS.cc" / "SS.cc" */
static void gb_fmt_time(u16 frames, char *out) {
    u32 cs  = (u32) frames * 100u / 30u;
    u32 tot = cs / 100, cc = cs % 100, mins = tot / 60, sec = tot % 60;
    s32 k = 0;
    char sepMin, sepSec;
    /* always show minutes (all fonts); MARIO 64 uses slide-timer ' " separators */
    if (gPgfxStyle == PGFX_STYLE_SM64) { sepMin = '\''; sepSec = '"'; }
    else                               { sepMin = ':';  sepSec = '.'; }
    if (mins >= 10) out[k++] = (char) ('0' + (mins / 10) % 10);
    out[k++] = (char) ('0' + mins % 10);
    out[k++] = sepMin;
    out[k++] = (char) ('0' + sec / 10);
    out[k++] = (char) ('0' + sec % 10);
    out[k++] = sepSec;
    out[k++] = (char) ('0' + cc / 10);
    out[k++] = (char) ('0' + cc % 10);
    out[k]   = '\0';
}

/* Built-in ENGLISH act names for the 15 main courses (index [course-1][act]).
   Used instead of the ROM's seg2_act_name_table so the ghost browser shows
   readable star names on EVERY region — on the JP ROM that table is Japanese
   (and our font can't render it). Strings are verbatim from text/us/courses.h. */
static const char *const sGbActNames[15][6] = {
    { "BIG BOB-OMB ON THE SUMMIT", "FOOTRACE WITH KOOPA THE QUICK", "SHOOT TO THE ISLAND IN THE SKY",
      "FIND THE 8 RED COINS", "MARIO WINGS TO THE SKY", "BEHIND CHAIN CHOMP'S GATE" },
    { "CHIP OFF WHOMP'S BLOCK", "TO THE TOP OF THE FORTRESS", "SHOOT INTO THE WILD BLUE",
      "RED COINS ON THE FLOATING ISLE", "FALL ONTO THE CAGED ISLAND", "BLAST AWAY THE WALL" },
    { "PLUNDER IN THE SUNKEN SHIP", "CAN THE EEL COME OUT TO PLAY?", "TREASURE OF THE OCEAN CAVE",
      "RED COINS ON THE SHIP AFLOAT", "BLAST TO THE STONE PILLAR", "THROUGH THE JET STREAM" },
    { "SLIP SLIDIN' AWAY", "LI'L PENGUIN LOST", "BIG PENGUIN RACE",
      "FROSTY SLIDE FOR 8 RED COINS", "SNOWMAN'S LOST HIS HEAD", "WALL KICKS WILL WORK" },
    { "GO ON A GHOST HUNT", "RIDE BIG BOO'S MERRY-GO-ROUND", "SECRET OF THE HAUNTED BOOKS",
      "SEEK THE 8 RED COINS", "BIG BOO'S BALCONY", "EYE TO EYE IN THE SECRET ROOM" },
    { "SWIMMING BEAST IN THE CAVERN", "ELEVATE FOR 8 RED COINS", "METAL-HEAD MARIO CAN MOVE!",
      "NAVIGATING THE TOXIC MAZE", "A-MAZE-ING EMERGENCY EXIT", "WATCH FOR ROLLING ROCKS" },
    { "BOIL THE BIG BULLY", "BULLY THE BULLIES", "8-COIN PUZZLE WITH 15 PIECES",
      "RED-HOT LOG ROLLING", "HOT-FOOT-IT INTO THE VOLCANO", "ELEVATOR TOUR IN THE VOLCANO" },
    { "IN THE TALONS OF THE BIG BIRD", "SHINING ATOP THE PYRAMID", "INSIDE THE ANCIENT PYRAMID",
      "STAND TALL ON THE FOUR PILLARS", "FREE FLYING FOR 8 RED COINS", "PYRAMID PUZZLE" },
    { "BOARD BOWSER'S SUB", "CHESTS IN THE CURRENT", "POLE-JUMPING FOR RED COINS",
      "THROUGH THE JET STREAM", "THE MANTA RAY'S REWARD", "COLLECT THE CAPS..." },
    { "SNOWMAN'S BIG HEAD", "CHILL WITH THE BULLY", "IN THE DEEP FREEZE",
      "WHIRL FROM THE FREEZING POND", "SHELL SHREDDIN' FOR RED COINS", "INTO THE IGLOO" },
    { "SHOCKING ARROW LIFTS!", "TOP O' THE TOWN", "SECRETS IN THE SHALLOWS & SKY",
      "EXPRESS ELEVATOR--HURRY UP!", "GO TO TOWN FOR RED COINS", "QUICK RACE THROUGH DOWNTOWN!" },
    { "SCALE THE MOUNTAIN", "MYSTERY OF THE MONKEY CAGE", "SCARY 'SHROOMS, RED COINS",
      "MYSTERIOUS MOUNTAINSIDE", "BREATHTAKING VIEW FROM BRIDGE", "BLAST TO THE LONELY MUSHROOM" },
    { "PLUCK THE PIRANHA FLOWER", "THE TIP TOP OF THE HUGE ISLAND", "REMATCH WITH KOOPA THE QUICK",
      "FIVE ITTY BITTY SECRETS", "WIGGLER'S RED COINS", "MAKE WIGGLER SQUIRM" },
    { "ROLL INTO THE CAGE", "THE PIT AND THE PENDULUMS", "GET A HAND",
      "STOMP ON THE THWOMP", "TIMED JUMPS ON MOVING BARS", "STOP TIME FOR RED COINS" },
    { "CRUISER CROSSING THE RAINBOW", "THE BIG HOUSE IN THE SKY", "COINS AMASSED IN A MAZE",
      "SWINGIN' IN THE BREEZE", "TRICKY TRIANGLES!", "SOMEWHERE OVER THE RAINBOW" }
};

/* build the variation label for a star-set: the built-in English act name(s) for
   a main course (e.g. "RED COINS ON THE FLOATING ISLE"), joined with
   " + 100 COINS" / " + PIPE"; non-main levels (Bowser/bonus) use generic
   STAR/PIPE/100 COINS. */
static void gb_var_name(s16 level, u8 stars, char *out) {
    s32 k = 0, b, first = 1;
    s8  course = gLevelToCourseNumTable[level - 1];
    s32 isMain = (course >= 1 && course <= 15);   /* 15 main courses */
    /* the 3 red-coin Bowser stages: the star is "8 red coins" -> show "REDS" */
    s32 isReds = (level == LEVEL_BITDW || level == LEVEL_BITFS || level == LEVEL_BITS);
    for (b = 0; b < 6; b++) {
        if (!(stars & (1 << b))) continue;
        if (!first && k < 54) { out[k++] = ' '; out[k++] = '+'; out[k++] = ' '; }
        first = 0;
        if (isMain) {
            const char *nm = sGbActNames[course - 1][b];
            while (*nm && k < 58) out[k++] = *nm++;
        } else if (level == LEVEL_PSS && k < 58) {
            /* PSS has two stars and isn't a main course (no act-name table), so the
               generic "STAR" label would collapse them. Split by act bit: act 1
               (bit 0) is the star in the exclamation BOX; act 2 (bit 1) is the
               under-time SPAWN star (interaction.c pss_end_slide). */
            const char *p;
            for (p = (b == 0) ? "BOX" : "STAR"; *p && k < 58; p++) out[k++] = *p;
        } else if (isReds && k < 58) {
            out[k++] = 'R'; out[k++] = 'E'; out[k++] = 'D'; out[k++] = 'S';
        } else if (k < 58) {
            out[k++] = 'S'; out[k++] = 'T'; out[k++] = 'A'; out[k++] = 'R';
        }
    }
    if ((stars & (1 << 6)) && k < 50) {           /* 100 coins */
        const char *p;
        if (!first) { out[k++] = ' '; out[k++] = '+'; out[k++] = ' '; }
        first = 0;
        for (p = "100 COINS"; *p; p++) out[k++] = *p;
    }
    if ((stars & (1 << 7)) && k < 54) {           /* pipe exit (Bowser: STAGE clear) */
        const char *p;
        if (!first) { out[k++] = ' '; out[k++] = '+'; out[k++] = ' '; }
        first = 0;
        for (p = isReds ? "STAGE" : "PIPE"; *p; p++) out[k++] = *p;
    }
    if (first) { out[k++] = 'S'; out[k++] = 'T'; out[k++] = 'R'; }
    out[k] = '\0';
}

/* draw a name on up to 2 lines, breaking at the last space before ~26 chars */
static void gb_wrap2(s32 x, s32 y0, s32 y1, const char *s) {
    char l1[40], l2[40];
    s32 i, brk, len;
    s32 maxc = gb_maxc();
    for (len = 0; s[len]; len++) {}
    if (len <= maxc) { pgfx_str(x, y0, s); return; }
    brk = -1;
    for (i = 0; i < maxc && s[i]; i++) if (s[i] == ' ') brk = i;
    if (brk < 0) brk = maxc;
    for (i = 0; i < brk && i < 39; i++) l1[i] = s[i];
    l1[i] = '\0';
    { s32 j = 0; for (i = (s[brk] == ' ') ? brk + 1 : brk; s[i] && j < 39; i++) l2[j++] = s[i]; l2[j] = '\0'; }
    pgfx_str(x, y0, l1);
    pgfx_str(x, y1, l2);
}

/* ONLINE: switch the browser to PROFILE scope for `who` (C-Down = your own name, C-Up =
   the hovered player). Re-opens at depth 0 (that player's stages). Empty name -> buzz. */
static void gb_open_profile(const char *who) {
    s32 k;
    if (who == NULL || who[0] == '\0') { menu_sfx(SOUND_MENU_CAMERA_BUZZ); return; }
    for (k = 0; k < 15 && who[k]; k++) sGBProfName[k] = who[k];
    sGBProfName[k] = '\0';
    sGBScope = GO_SCOPE_PROFILE;
    sGBn = 0; sOlStageN = 0; sOlStarN = 0;
    ghost_online_browse_begin((u8) GHOST_REGION, GO_BROWSE_STAGES, 0, 0,
                              GO_SCOPE_PROFILE, sGBProfName);
    sOlMode = GO_BROWSE_STAGES;
    sGBState = 3; sGBdepth = 0; sGBcur = 0; sGBscr = 0;
    menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
}

/* ONLINE: leave a profile and go back to the GLOBAL DB browser (re-fetches STAGES; the
   daemon keeps a separate warm cache for global, so this is quick). */
static void gb_open_global(void) {
    sGBScope = GO_SCOPE_GLOBAL;
    sGBProfName[0] = '\0';
    sGBn = 0; sOlStageN = 0; sOlStarN = 0;
    ghost_online_browse_begin((u8) GHOST_REGION, GO_BROWSE_STAGES, 0, 0,
                              GO_SCOPE_GLOBAL, NULL);
    sOlMode = GO_BROWSE_STAGES;
    sGBState = 3; sGBdepth = 0; sGBcur = 0; sGBscr = 0;
    menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
}

static void update_ghost_browse(void) {
    u16 p = gPlayer1Controller->buttonPressed;

#if PRACTICE_ENABLE_GHOSTS
    /* EMU async: the plugin services the mailbox between frames; pump our result
       poll here (ghost_save_flow_tick doesn't run while the menu is open).
       ONLINE mode uses the daemon-relay LIST/DOWNLOAD path (sGBState 3/4/5/6),
       NOT the local file mailbox — so guard on !gGhostOnline, else this block would
       swallow the online states (sGBState != 1/2) and the online parser below would
       never run (browser stuck on "LOADING LIST" on the EMU build). */
    if (gGhostBackend == GHOST_BACKEND_EMU && !gGhostOnline && sGBState != 0) {
        ghost_mbx_tick();
        if (gMbxState != 0) return;                 /* still waiting */
        if (sGBState == 1) {                        /* LIST finished */
            if (gMbxResult == 0) {
                volatile struct GhostMbx_s *m = ghost_mbx_ptr();
                /* Ghost Pager marks its pages; the plain plugin only ever has one */
                s32 paged = (m->errCode == 0x50414745u);
                s32 page = (s32) m->count, base = paged ? (s32) m->index : 0;
                s32 cnt = base + page, i, j, k;
                if (cnt > GHOST_BROWSE_MAX) cnt = GHOST_BROWSE_MAX;
                for (i = base, j = 0; i < cnt; i++, j++) {
                    for (k = 0; k < 12 && m->entries[j].name[k]; k++)
                        sGB[i].name[k] = m->entries[j].name[k];
                    sGB[i].name[k] = '\0';
                    sGB[i].level  = (u8) m->entries[j].level;
                    sGB[i].stars  = (u8) m->entries[j].stars;
                    sGB[i].time   = (u16) m->entries[j].timeFrames;
                    sGB[i].method = (u8) (m->entries[j].method & 0xFF);
                    sGB[i].sub    = (u8) ((m->entries[j].method >> 8) & 1u);  /* bit8: in a per-level subfolder (DLL) vs legacy flat */
                }
                sGBn = cnt;
                if (paged && page == GMBX_LIST_MAX && cnt < GHOST_BROWSE_MAX) {
                    ghost_mbx_next(0, (u32) cnt);    /* fetch the next page */
                    ghost_mbx_submit(GMBX_CMD_LIST, 0u, 0u);
                    return;
                }
            }
            sGBState = 0;
        } else if (sGBState == 2) {                 /* LOAD finished */
            gGhostLoadRes = (gMbxResult == 0) ? ghost_file_load_finish(gMbxLoadLen) : -1;
            if (gGhostLoadRes == 0) {
                sGBdepth = 3; sGBpick = 0; sGBpickStick = 0;
                menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
            } else {
                menu_sfx(SOUND_MENU_CAMERA_BUZZ);
            }
            sGBState = 0;
        }
        return;
    }

    /* ONLINE async: lazy browse parse (sGBState 3) + download (4) + delete (6).
       ghost_online_tick runs from practice_global_update even with the menu open, so
       here we just poll the result state. The browse result's shape depends on sOlMode
       (the mode of the request we sent): STAGES / STARS / GHOSTS. */
    if (gGhostOnline && sGBState != 0) {
        if (sGBState == 3) {
            s32 ls = ghost_online_list_state();
            if (ls == GO_LS_READY) {
                const u8 *b = gGhostPlayback;
                u32 ln = ghost_online_list_len(), pos = 2;
                s32 cnt = (ln >= 2) ? (((s32) b[0] << 8) | b[1]) : 0;
                s32 i;
                if (sOlMode == GO_BROWSE_STAGES) {           /* { u8 level, u16 count } */
                    if (cnt > GB_OL_MAX) cnt = GB_OL_MAX;
                    sOlStageN = 0;
                    for (i = 0; i < cnt; i++) {
                        if (pos + 3 > ln) break;
                        sOlStageLvl[sOlStageN] = b[pos];
                        sOlStageCnt[sOlStageN] = (u16) (((u16) b[pos + 1] << 8) | b[pos + 2]);
                        pos += 3; sOlStageN++;
                    }
                    sGBdepth = 0; sGBcur = 0; sGBscr = 0;
                } else if (sOlMode == GO_BROWSE_STARS) {     /* { u8 starMask, u16 count } */
                    if (cnt > GB_OL_MAX) cnt = GB_OL_MAX;
                    sOlStarN = 0;
                    for (i = 0; i < cnt; i++) {
                        if (pos + 3 > ln) break;
                        sOlStarMask[sOlStarN] = b[pos];
                        sOlStarCnt[sOlStarN]  = (u16) (((u16) b[pos + 1] << 8) | b[pos + 2]);
                        pos += 3; sOlStarN++;
                    }
                    sGBdepth = 1; sGBcur = 0; sGBscr = 0;
                } else {                                     /* GO_BROWSE_GHOSTS: one star's times */
                    if (cnt > GHOST_BROWSE_MAX) cnt = GHOST_BROWSE_MAX;
                    sGBn = 0;
                    for (i = 0; i < cnt; i++) {
                        u8 course, lvl, stars, mth, nl; u16 tm; u32 id, k;
                        if (pos + 11 > ln) break;
                        course = b[pos]; lvl = b[pos + 1]; stars = b[pos + 2];
                        tm  = (u16) (((u16) b[pos + 3] << 8) | b[pos + 4]);
                        mth = b[pos + 5];
                        id  = ((u32) b[pos + 6] << 24) | ((u32) b[pos + 7] << 16)
                            | ((u32) b[pos + 8] << 8) | b[pos + 9];
                        nl  = b[pos + 10];
                        pos += 11;
                        if (pos + nl > ln) break;
                        sGB[sGBn].name[0] = '\0';
                        sGB[sGBn].sub     = 0;   /* ONLINE: loaded by DB id, not a path */
                        sGB[sGBn].level   = lvl ? lvl : gb_course_to_level(course);
                        sGB[sGBn].stars   = stars;
                        sGB[sGBn].time    = tm;
                        sGB[sGBn].method  = mth;
                        sGB[sGBn].id      = id;
                        for (k = 0; k < nl && k < 15; k++) sGB[sGBn].player[k] = (char) b[pos + k];
                        sGB[sGBn].player[k] = '\0';
                        pos += nl;
                        sGBn++;
                    }
                    sGBdepth = 2; sGBcur = 0; sGBscr = 0;
                }
                ghost_online_list_reset();
                sGBState = 0;
            } else if (ls == GO_LS_ERR) {
                ghost_online_list_reset();
                sGBState = 0;   /* leave the current view empty -> "NO GHOSTS" */
            }
            return;
        }
        if (sGBState == 4) {
            s32 ds = ghost_online_download_state();
            if (ds == GO_DS_READY) {
                gGhostLoadRes = ghost_file_load_finish(ghost_online_download_len());
                ghost_online_download_reset();
                if (gGhostLoadRes == 0) {
                    sGBdepth = 3; sGBpick = 0; sGBpickStick = 0;
                    menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
                } else {
                    menu_sfx(SOUND_MENU_CAMERA_BUZZ);
                }
                sGBState = 0;
            } else if (ds == GO_DS_ERR) {
                gGhostLoadRes = -1;
                ghost_online_download_reset();
                menu_sfx(SOUND_MENU_CAMERA_BUZZ);
                sGBState = 0;
            }
            return;
        }
        if (sGBState == 6) {                   /* P5b: delete-wait */
            s32 xs = ghost_online_delete_state();
            if (xs == GO_XS_OK) {
                s32 di, k;
                for (di = 0; di < sGBn; di++) if (sGB[di].id == sGBDelId) break;
                if (di < sGBn) {
                    for (k = di; k < sGBn - 1; k++) sGB[k] = sGB[k + 1];
                    sGBn--;
                    /* keep the star-set metadata honest — ONLY when a time was actually
                       removed: one fewer for this star, and drop the star entirely once
                       its last time is gone (so going back to depth 1 won't show an empty
                       star-set). */
                    for (k = 0; k < sOlStarN; k++) {
                        if (sOlStarMask[k] != (u8) sGBselStars) continue;
                        if (sOlStarCnt[k] > 0) sOlStarCnt[k]--;
                        if (sOlStarCnt[k] == 0) {
                            s32 m;
                            for (m = k; m < sOlStarN - 1; m++) {
                                sOlStarMask[m] = sOlStarMask[m + 1];
                                sOlStarCnt[m]  = sOlStarCnt[m + 1];
                            }
                            sOlStarN--;
                        }
                        break;
                    }
                }
                gb_build_view();
                if (sGBviewN == 0) { sGBdepth = 1; sGBcur = 0; sGBscr = 0; }
                else if (sGBcur >= sGBviewN) sGBcur = sGBviewN - 1;
                ghost_online_delete_reset();
                menu_sfx(SOUND_MENU_PAUSE);
                sGBState = 0;
            } else if (xs == GO_XS_ERR) {
                ghost_online_delete_reset();
                menu_sfx(SOUND_MENU_CAMERA_BUZZ);
                sGBState = 0;
            }
            return;
        }
    }
#endif

    /* depth 3: REPLAY / RACE picker. The ghost is already loaded; here we
       just choose the mode. DPAD-L/R or the analog stick toggles, A starts the
       chosen mode, B drops back to the times list (handled by the global B). */
    if (sGBdepth == 3) {
        s16 sx  = gPlayer1Controller->stickX;
        s32 dir = (sx < -48) ? -1 : (sx > 48) ? 1 : 0;
        s32 old = sGBpick;
        if (p & L_JPAD) sGBpick = 0;
        if (p & R_JPAD) sGBpick = 1;
        if (dir != 0 && dir != sGBpickStick) sGBpick = (dir < 0) ? 0 : 1;
        sGBpickStick = dir;
        if (sGBpick != old) menu_sfx(SOUND_MENU_CHANGE_SELECT);
        if (p & A_BUTTON) {
            if (sGBpick == 0) ghost_request_replay();
            else              ghost_request_race();
            practice_menu_close();
        }
        return;
    }

    gb_build_view();
    if (sGBdepth == 0) {                  /* 2-column grid (like STAGE SELECT) */
        /* Up/Down wrap: past the top row jumps to the bottom row (same column,
           clamped to the last valid cell) and vice versa. */
        if (sNavStepU && sGBviewN > 0) {
            if (sGBcur >= 2) sGBcur -= 2;
            else {
                s32 last = ((sGBviewN - 1) / 2) * 2 + (sGBcur & 1);
                if (last >= sGBviewN) last = sGBviewN - 1;
                sGBcur = last;
            }
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        }
        if (sNavStepD && sGBviewN > 0) {
            if (sGBcur + 2 < sGBviewN) sGBcur += 2;
            else { s32 col = sGBcur & 1; sGBcur = (col < sGBviewN) ? col : 0; }
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        }
        /* Left/Right wrap between the two columns (col 0 <-> col 1 of this row). */
        if (sNavStepL && sGBviewN > 0) {
            s32 old = sGBcur;
            if (sGBcur & 1) sGBcur--;
            else if (sGBcur + 1 < sGBviewN) sGBcur++;   /* wrap to col 1 */
            if (sGBcur != old) menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        }
        if (sNavStepR && sGBviewN > 0) {
            s32 old = sGBcur;
            if (!(sGBcur & 1) && sGBcur + 1 < sGBviewN) sGBcur++;
            else if (sGBcur & 1) sGBcur--;              /* wrap to col 0 */
            if (sGBcur != old) menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        }
    } else {                              /* single-column list (wraps top<->bottom) */
        if (sNavStepU && sGBviewN > 0) { sGBcur = (sGBcur > 0) ? sGBcur - 1 : sGBviewN - 1; menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE); }
        if (sNavStepD && sGBviewN > 0) { sGBcur = (sGBcur < sGBviewN - 1) ? sGBcur + 1 : 0; menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE); }
    }
    if (sGBdepth == 2 && (p & (L_CBUTTONS | R_CBUTTONS | L_JPAD | R_JPAD))) {
        sGBsort = (p & (R_CBUTTONS | R_JPAD)) ? (sGBsort + 1) % 3 : (sGBsort + 2) % 3;
        menu_sfx(SOUND_MENU_CHANGE_SELECT);
    }
#if PRACTICE_ENABLE_GHOSTS
    /* ONLINE profile jumps (only when idle — not mid-load): C-Down opens YOUR profile from
       anywhere (without Z, which is the delete combo below); C-Up on a hovered time opens
       THAT player's profile. Both switch to PROFILE scope and re-open at depth 0. */
    if (gGhostOnline && sGBState == 0) {
        if ((p & D_CBUTTONS) && !(gPlayer1Controller->buttonDown & Z_TRIG)) {
            gb_open_profile(gGhostOnlineUser);   /* "my ghosts" */
            return;
        }
        if ((p & U_CBUTTONS) && sGBdepth == 2 && sGBviewN > 0) {
            gb_open_profile(sGB[sGBview[sGBcur]].player);   /* hovered player's ghosts */
            return;
        }
    }
#endif
    /* Delete the hovered ghost: hold Z + C-Down ~0.5 s on its time (depth 2).
       Live-deletes the .uhg from SD (N64) or the EMU folder (plugin), then drops
       it from the list. */
    if (sGBdepth == 2 && sGBviewN > 0
        && (gPlayer1Controller->buttonDown & Z_TRIG)
        && (gPlayer1Controller->buttonDown & D_CBUTTONS)) {
        if (++sGBDelHold == ZHOLD_FRAMES) {
            s32 gi = sGBview[sGBcur], k;
            char nm[20];
#if PRACTICE_ENABLE_GHOSTS
            if (gGhostOnline) {
                /* OWNER-ONLY on the console (even for admin accounts): the logged-in
                   name (from the PONG) must match the ghost's uploader, else buzz and
                   don't delete. The server bridge path enforces this too. */
                s32 m = 1, kk;
                for (kk = 0; kk < 15; kk++) {
                    char a = gGhostOnlineUser[kk], b = sGB[gi].player[kk];
                    if (a != b) { m = 0; break; }
                    if (a == '\0') break;   /* both terminated identically -> match */
                }
                if (!m || gGhostOnlineUser[0] == '\0') {
                    menu_sfx(SOUND_MENU_CAMERA_BUZZ);   /* "geht nicht" */
                    sGBDelHold = 0;
                    return;
                }
                sGBDelId = sGB[gi].id;
                ghost_online_delete_begin(sGB[gi].id);
                sGBState = 6;
                menu_sfx(SOUND_MENU_PAUSE);
                return;
            }
#endif
            gb_relname(nm, gi);   /* "<ABBR>/G####.UHG" -> subfolder-aware delete */
#if PRACTICE_ENABLE_GHOSTS
            if (gGhostBackend == GHOST_BACKEND_EMU) ghost_mbx_delete(nm);
            else                                    ghost_file_delete(nm);
#endif
            for (k = gi; k < sGBn - 1; k++) sGB[k] = sGB[k + 1];   /* drop from list */
            if (sGBn > 0) sGBn--;
            gb_build_view();
            if (sGBviewN == 0) { sGBdepth = 1; sGBcur = 0; sGBscr = 0; }
            else if (sGBcur >= sGBviewN) sGBcur = sGBviewN - 1;
            menu_sfx(SOUND_MENU_PAUSE);
        }
        return;   /* consume the hold; don't also process A/nav this frame */
    } else {
        sGBDelHold = 0;
    }
    if ((p & A_BUTTON) && sGBviewN > 0) {
        if (sGBdepth == 0) {
            sGBselLevel = sGBview[sGBcur];
#if PRACTICE_ENABLE_GHOSTS
            if (gGhostOnline) {
                /* ONLINE: lazily ask the daemon for THIS stage's star-sets (same scope);
                   depth advances to 1 when the result lands (parsed above). */
                ghost_online_browse_begin((u8) GHOST_REGION, GO_BROWSE_STARS, (u8) sGBselLevel, 0,
                                          (u8) sGBScope, sGBProfName);
                sOlMode  = GO_BROWSE_STARS;
                sGBState = 3;
                menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
                return;
            }
#endif
            sGBdepth = 1; sGBcur = 0; sGBscr = 0;
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        } else if (sGBdepth == 1) {
            sGBselStars = sGBview[sGBcur];
#if PRACTICE_ENABLE_GHOSTS
            if (gGhostOnline) {
                /* ONLINE: drop the previous star's times from RAM, then ask the daemon
                   for THIS star's times (cap 256, same scope); depth advances to 2. */
                sGBn = 0;
                ghost_online_browse_begin((u8) GHOST_REGION, GO_BROWSE_GHOSTS,
                                          (u8) sGBselLevel, (u8) sGBselStars,
                                          (u8) sGBScope, sGBProfName);
                sOlMode  = GO_BROWSE_GHOSTS;
                sGBState = 3;
                menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
                return;
            }
#endif
            sGBdepth = 2; sGBcur = 0; sGBscr = 0;
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        } else {
            s32 gi = sGBview[sGBcur], k = 0;
            char path[40];
            char rel[20];
            const char *q; char *nm;
#if PRACTICE_ENABLE_GHOSTS
            if (gGhostOnline) {
                /* ONLINE: download the DB ghost by id into RAM (async); the wait
                   handler opens the REPLAY/RACE picker once it lands. */
                ghost_online_download_begin(sGB[gi].id);
                sGBState = 4;
                menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
                return;
            }
            if (gGhostBackend == GHOST_BACKEND_EMU) {
                /* EMU: async LOAD by filename — the wait handler at the top opens
                   the REPLAY/RACE picker (depth 3) once the DLL has filled RAM. */
                gb_relname(sGBLoadName, gi);   /* "<ABBR>/G####.UHG" -> DLL resolves the subfolder */
                ghost_mbx_load(sGBLoadName);
                sGBState = 2;
                menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
                return;
            }
#endif
            gb_relname(rel, gi);
            for (q = GHOST_DIR_ABS "/"; *q; q++) path[k++] = *q;
            for (nm = rel; *nm; nm++) path[k++] = *nm;
            path[k] = '\0';
            gGhostLoadRes = ghost_file_load(path);
            /* A on a TIME loads the ghost, then opens the REPLAY/RACE picker
               (depth 3). The actual start fires on A there (replay vs race). */
            if (gGhostLoadRes == 0) {
                sGBdepth = 3; sGBpick = 0; sGBpickStick = 0;
                menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
            }
        }
    }
}

/* Bottom-right "NAME: G####" of the currently-selected ghost (depth 2 + 3). The
   on-disk .uhg filename, extension stripped. Works on N64 (SD) and EMU (bridge)
   — both fill sGB[].name. */
static void gb_render_sel_name(void) {
    char line[24];
    s32 gi, k, j = 0;
    const char *p;
    if (sGBviewN == 0 || sGBcur >= sGBviewN) return;
    gi = sGBview[sGBcur];
#if PRACTICE_ENABLE_GHOSTS
    if (gGhostOnline) {              /* ONLINE: the ghost's uploader (any player in GLOBAL) */
        for (p = "BY "; *p; p++) line[j++] = *p;
        for (k = 0; k < 15 && sGB[gi].player[k]; k++) line[j++] = sGB[gi].player[k];
        line[j] = '\0';
        pgfx_str_r(MX_RIGHT, FOOT_Y, line);
        return;
    }
#endif
    for (p = "NAME "; *p; p++) line[j++] = *p;
    for (k = 0; k < 12 && sGB[gi].name[k] && sGB[gi].name[k] != '.'; k++) line[j++] = sGB[gi].name[k];
    line[j] = '\0';
    pgfx_str_r(MX_RIGHT, FOOT_Y, line);
}

/* ONLINE: the page-header string — "PROFILE: <name>" while viewing a player's profile
   (so you always see whose ghosts these are), else the plain "GHOSTS" title for the global
   DB browser. Rendered centered at MY_HEAD by the shared header code. */
static const char *gb_header_str(void) {
    static char hdr[9 + 15 + 1];   /* "PROFILE: " + up to 15-char name + NUL */
    s32 k = 0, j;
    const char *p;
    if (!gGhostOnline || sGBScope != GO_SCOPE_PROFILE) return "GHOSTS";
    for (p = "PROFILE: "; *p; p++) hdr[k++] = *p;
    for (j = 0; j < 15 && sGBProfName[j]; j++) hdr[k++] = sGBProfName[j];
    hdr[k] = '\0';
    return hdr;
}

/* ONLINE: one hint line just UNDER the page header (top of the visible frame). The bottom
   ~8px are the console's black overscan bar (the safe area is ~313x224, not 320x240), so a
   readable hint goes up here, never at the bottom. GLOBAL: C-Down = my ghosts, and on the
   times list C-Up = view the hovered player. PROFILE: B = back to the whole DB. */
static void gb_render_scope(void) {
    if (!gGhostOnline) return;
    if (sGBScope == GO_SCOPE_PROFILE)
        pgfx_str(MX_LEFT, MY_HEAD - 16, "B: ALL GHOSTS");
    else if (sGBdepth == 2)
        pgfx_str(MX_LEFT, MY_HEAD - 16, "C-UP PLAYER  C-DN MINE");
    else
        pgfx_str(MX_LEFT, MY_HEAD - 16, "C-DN: MY GHOSTS");
}

/* the level select's names; ghost_level_abbr also names the folders, so it stays */
static const char *gb_level_label(s16 level) {
    if (level == LEVEL_VCUTM) return "VC";
    if (level == LEVEL_WMOTR) return "CLOUD";
    if (level == LEVEL_COTMC) return "MC";
    if (level == LEVEL_TOTWC) return "WC";
    if (level == LEVEL_SA)    return "AQUA";
    return ghost_level_abbr(level);
}

static void render_ghost_browse(void) {
    s32 i, y;
    char buf[16];

#if PRACTICE_ENABLE_GHOSTS
    if (sGBState != 0 && (gGhostOnline || gGhostBackend == GHOST_BACKEND_EMU)) {
        /* sGBState 1/3 = LIST wait, 2/4 = LOAD/DOWNLOAD wait, 6 = delete. */
        pgfx_str(MX_LEFT + PGFX_SP + 2, MY_ITEMS,
                 (sGBState == 1 || sGBState == 3) ? "LOADING LIST..."
                 : (sGBState == 6) ? "DELETING..." : "LOADING...");
        return;
    }
#endif

    /* depth 3: REPLAY / RACE picker — selected time on top, two choices
       with a cursor. (sGBcur still points at the chosen time from depth 2.) */
    if (sGBdepth == 3) {
        s32 cx = PRACTICE_SCREEN_W / 2;
        gb_build_view();
        if (sGBviewN > 0 && sGBcur < sGBviewN) {
            gb_fmt_time(sGB[sGBview[sGBcur]].time, buf);
            pgfx_str_timer(cx - pgfx_strw_timer(buf) / 2, MY_ITEMS, buf);
        }
        pgfx_str(cx - 60, MY_ITEMS - MY_STEP, "REPLAY");
        pgfx_str(cx + 24, MY_ITEMS - MY_STEP, "RACE");
        pgfx_str((sGBpick == 0) ? (cx - 76) : (cx + 8), MY_ITEMS - MY_STEP, ">");
        pgfx_str(cx - pgfx_strw("A: START   B: BACK") / 2, MY_ITEMS - 2 * MY_STEP,
                 "A: START   B: BACK");
        gb_render_sel_name();   /* NAME: G#### bottom-right */
        return;
    }

    gb_build_view();
    if (sGBviewN == 0) {
        pgfx_str(MX_LEFT + PGFX_SP + 2, MY_ITEMS, "NO GHOSTS");
        gb_render_scope();
        return;
    }
    if (sGBdepth == 0) {                  /* 2-column level grid (like STAGE SELECT) */
        s32 r, c, idx, row, rows = (sGBviewN + 1) / 2;
        for (r = 0; r < LVL_VIS; r++) {
            row = sGBscr + r;
            y   = LVL_TOP - r * LVL_STEP;
            for (c = 0; c < 2; c++) {
                s32 x = (c == 0) ? LVL_COL0_X : LVL_COL1_X;
                idx = row * 2 + c;
                if (idx >= sGBviewN) continue;
                if (idx == sGBcur) menu_cursor(x - 4, 148, y);
                pgfx_str(x + PGFX_SP + 7, y, gb_level_label((s16) sGBview[idx]));
            }
        }
        if (sGBscr > 0)              pgfx_str(300, LVL_TOP - 5, "[");
        if (sGBscr + LVL_VIS < rows) pgfx_str(300, LVL_TOP - (LVL_VIS - 1) * LVL_STEP, "\\");
        gb_render_scope();
        return;
    }
    if (sGBdepth == 1) {                  /* variations: tightly-stacked star names */
        s32 cy = MY_ITEMS, shown = 0;
        for (i = sGBscr; i < sGBviewN; i++) {
            char nm[64];
            s32 nlines;
            gb_var_name(sGBselLevel, (u8) sGBview[i], nm);
            nlines = gb_name_lines(nm);         /* matches gb_wrap2's break point */
            if (cy - (nlines - 1) * GB_VLINE_H < 24) break;   /* no vertical room */
            if (i == sGBcur) pgfx_star(PANEL_X + 1, PGFX_SY(cy) - 4);
            gb_wrap2(ROW_X, cy, cy - GB_VLINE_H, nm);
            cy -= nlines * GB_VLINE_H + GB_VAR_GAP;
            shown++;
        }
        if (sGBscr > 0)                  pgfx_str(PRACTICE_SCREEN_W / 2 - 4, MY_ITEMS + 6, "[");
        if (sGBscr + shown < sGBviewN)   pgfx_str(PRACTICE_SCREEN_W / 2 - 4, cy + GB_VAR_GAP, "\\");
        gb_render_scope();
        return;
    }
    /* depth 2: times list (+ sort mode) */
    for (i = sGBscr; i < sGBviewN && (i - sGBscr) < ROWS_VIS; i++) {
        y = item_y(i - sGBscr);
        if (y < 20) break;
        if (i == sGBcur) menu_cursor(PANEL_X, PANEL_W, y);
        gb_fmt_time(sGB[sGBview[i]].time, buf);
        pgfx_str_timer(ROW_X, y, buf);
        {   /* TIMING tag right after the time (gTimerDisplayMode): X = XCAM,
               GX = GRABX, G = GRAB/ALWAYS (both stop at the grab frame) */
            u8 mth = sGB[sGBview[i]].method;
            const char *tag = (mth == 1) ? "X" : (mth == 3) ? "GX" : "G";
            pgfx_str(ROW_X + pgfx_strw_timer(buf) + PGFX_SP, y, tag);
        }
    }
    pgfx_str(MX_LEFT + PGFX_SP + 2, item_y(ROWS_VIS),
             (sGBsort == 0) ? "< BEST >" : (sGBsort == 1) ? "< WORST >" : "< NEW >");
    if (sGBscr > 0)
        pgfx_str(PRACTICE_SCREEN_W / 2 - 4, MY_ITEMS + MY_STEP - 5, "[");
    if (sGBscr + ROWS_VIS < sGBviewN)
        pgfx_str(PRACTICE_SCREEN_W / 2 - 4, item_y(ROWS_VIS) + 3, "\\");
    gb_render_sel_name();   /* BY <player> of the hovered ghost, bottom-right */
    gb_render_scope();
}
#endif

/* ---------------------------------------------------------------------------
   Main update
   --------------------------------------------------------------------------- */
/* Run mode: its start shows only the CHALLENGE page, on the file select */
static s32 sRunPick = 0;

void practice_menu_challenge_open(void) {
    static const SubItem sSkinItem =
        { "MARIO SKIN", STYPE_TOGGLE, &gRunSkin, 0,0, 0, NULL, NULL, NULL, 0 };
    s32 i;

    sRunItems[0] = sSkinItem;
    for (i = 0; i < N_CHALLENGE_ITEMS; i++) sRunItems[i + 1] = sChallengeItems[i];
    sRunPick = 1;
    sNavDepth = 0;
    sPage = PAGE_CHALLENGE;
    sSubCursor = 0;
    sSubScrollOff = 0;
    sHoldDir = 0;
    sHoldFrames = 0;
    practice_menu_open();
}

void practice_menu_challenge_close(void) {
    sRunPick = 0;
    sPage = PAGE_CATEGORIES;
    sSubCursor = 0;
    sSubScrollOff = 0;
    practice_menu_close();
}

/* L + R = RANDOM LEVEL: one of the 16 main course entries of the level select */
void practice_menu_random_level(void) {
    static u8 sLast = 0xFF;
    u32 v = osGetCount();
    const LvlEntry *e;
    s32 pick;

    /* the low bits of the counter alone repeat on some emulators */
    v ^= (v >> 5) ^ (v >> 11) ^ (v >> 17);
    v += gGlobalTimer * 7;
    pick = v % 16;
    if (pick == sLast) pick = (pick + 1) % 16;
    sLast = pick;
    e = &sLevels[pick];

    if (gPracticeScenario == PRACTICE_SCENARIO_LAKITU_SKIP) {
        savefile_lakitu_restore(); gNeverEnteredCastle = FALSE;
        practice_lakitu_skip_teardown();
    }
    gPracticeScenario = PRACTICE_SCENARIO_NONE;
    gPracticeEntryOther = 0;
    practice_request_levelsel_warp(e->levelNum, e->area, e->node, e->arg);
}

void practice_menu_update(void) {
    u16 p;
    if (!sOpen_flag) return;

    /* the frame the menu opened, the opening DPAD-Down is still in the
       pressed/held set — swallow ALL input this frame so the menu appears
       exactly where it was left, without stepping one entry down. */
    if (sSwallowOpenFrame) {
        sSwallowOpenFrame = 0;
        compute_nav();        /* prime the hold-repeat state, discard steps */
        return;
    }

    /* DPAD step flags (tap + hold-repeat) for this frame */
    compute_nav();

    p = gPlayer1Controller->buttonPressed;

    if (p & ~A_BUTTON) sConfirm = NULL;   /* any other button calls it off */

    /* R: toggle between CATEGORIES and LEVEL SELECT from anywhere (not while
       the reposition editor owns the input) */
    if ((p & R_TRIG) && sPage != PAGE_HUD_EDIT) {
        /* R cycles the MAIN views. With Ghosts on, the Ghost Browser is a 3rd page:
           MAIN MENU -> STAGE SELECT -> GHOST BROWSER -> MAIN MENU. From a sub-page,
           R escapes to STAGE SELECT (as before). */
        if (sPage == PAGE_CATEGORIES) {
            sPage = PAGE_LEVELSEL;
        } else if (sPage == PAGE_LEVELSEL) {
#if PRACTICE_ENABLE_GHOSTS
            if (gGhostsEnabled) ghost_browse_open();   /* -> PAGE_GHOST_BROWSE */
            else sPage = PAGE_CATEGORIES;
#else
            sPage = PAGE_CATEGORIES;
#endif
        }
#if PRACTICE_ENABLE_GHOSTS
        else if (sPage == PAGE_GHOST_BROWSE) {
            sPage = PAGE_CATEGORIES;
        }
#endif
        else {
            sPage = PAGE_LEVELSEL;
        }
        menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        return;
    }

    /* L: instant close from anywhere; reopens at the same page/cursor */
    if (p & L_TRIG) {
        practice_menu_close();
        return;
    }

    /* B: one page back through the sub-pages; on a top-level page (MAIN MENU /
       STAGE SELECT) it closes the menu (which also flushes the settings). */
    if (p & B_BUTTON) {
        if (sPage == PAGE_LEVELSEL_OTH) {
            sPage = PAGE_LEVELSEL;
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
            return;
        }
#if PRACTICE_ENABLE_GHOSTS
        if (sPage == PAGE_GHOST_BROWSE) {
            if (sGBdepth > 0) {               /* go up one browser depth */
                /* ONLINE: leaving the times list (depth 2) UNLOADS that star's ghosts
                   from RAM — the tiny stage/star metadata stays, so only the current
                   view is ever held. Re-picking a star re-fetches its times. */
                if (gGhostOnline && sGBdepth == 2) sGBn = 0;
                sGBdepth--; sGBcur = 0; sGBscr = 0;
                sGBNameFocus = 0;
            } else if (gGhostOnline && sGBScope == GO_SCOPE_PROFILE) {
                gb_open_global();             /* leave a player's profile -> back to global DB */
                return;
            } else {                          /* main page: back to MAIN MENU */
                sPage = PAGE_CATEGORIES;
            }
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
            return;
        }
#endif
        if (sPage != PAGE_CATEGORIES && sPage != PAGE_SUBMENU
            && sPage != PAGE_LEVELSEL && sNavDepth > 0) {
#if PRACTICE_ENABLE_HUD_REPOSITION
            if (sPage == PAGE_HUD_EDIT) hud_repos_close();
#endif
            /* back to the page this one was opened from */
            sNavDepth--;
            sPage         = sNavStack[sNavDepth].page;
            sSubCursor    = sNavStack[sNavDepth].cursor;
            sSubScrollOff = sNavStack[sNavDepth].scroll;
            sHoldDir      = 0;
            sHoldFrames   = 0;
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        } else if (sPage == PAGE_SUBMENU) {
            sPage = PAGE_CATEGORIES;
            menu_sfx(SOUND_MENU_MESSAGE_NEXT_PAGE);
        } else {
            /* top level (categories / level select) -> close + save */
            practice_menu_close();
        }
        return;
    }

    if (sPage == PAGE_CATEGORIES) update_categories();
    else if (sPage == PAGE_LEVELSEL) update_levelsel();
    else if (sPage == PAGE_LEVELSEL_OTH) update_levelsel_other();
#if PRACTICE_ENABLE_GHOSTS
    else if (sPage == PAGE_GHOST_BROWSE) update_ghost_browse();
#endif
#if PRACTICE_ENABLE_VALUES
    else if (sPage == PAGE_VALUES_CUSTOM) {
        p |= (p >> 8) & 0xF;   /* the D-pad does the same as the C buttons */
        values_custom_input(p, gPlayer1Controller->buttonDown);
        if (p & (U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS | Z_TRIG))
            menu_sfx(SOUND_MENU_CHANGE_SELECT);
#if PRACTICE_ENABLE_SETTINGS
        if (p & (U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS | Z_TRIG))
            settings_mark_dirty();
#endif
    }
#endif
#if PRACTICE_ENABLE_HUD_REPOSITION
    else if (sPage == PAGE_HUD_EDIT)
        hud_repos_update(p);
#endif
    else update_submenu();   /* SUBMENU + all nested pages */
}

/* ---------------------------------------------------------------------------
   Render helpers
   --------------------------------------------------------------------------- */
static s32 item_y(s32 idx_in_view) {
    return MY_ITEMS - idx_in_view * MY_STEP;
}

/* ---------------------------------------------------------------------------
   Categories render
   --------------------------------------------------------------------------- */
static void render_categories(void) {
    s32 i, y;
    /* the big font scrolls; the others fit every tab with a tighter pitch */
    s32 big = gPgfxStyle == PGFX_STYLE_SM64;
    s32 rows = big ? ROWS_VIS : N_CATS;
    for (i = sCatScroll; i < N_CATS && (i - sCatScroll) < rows; i++) {
        y = big ? item_y(i - sCatScroll) : MY_ITEMS + 12 - i * 16;
        if (y < 20) break;
        if (i == sCatCursor) menu_cursor(PANEL_X, PANEL_W, y);
        pgfx_str(ROW_X, y, sCatNames[i]);
    }
    if (big) menu_scrollbar(sCatScroll, ROWS_VIS, N_CATS, MY_ITEMS, MY_STEP);
    menu_footer(sCatHelp[sCatCursor]);
}

/* ---------------------------------------------------------------------------
   Submenu render
   --------------------------------------------------------------------------- */
/* a switched-off row is drawn grey */
static s32 item_is_off(const SubItem *it) {
    if (it->var == NULL) return 0;
    if (it->stype == STYPE_TOGGLE) return *it->var == 0;
    if (it->stype == STYPE_CYCLE && it->cycleLabels) {
        const char *l = it->cycleLabels[*it->var];
        return l[0] == 'O' && l[1] == 'F' && l[2] == 'F' && l[3] == 0;
    }
    return 0;
}

static const char *item_help(const SubItem *it) {
    s32 i;
    if (it == sConfirm) return "PRESS A AGAIN TO DO IT";
    if (it->stype == STYPE_ACTION) {
        if (it->action == preset_save_action) return "MAKES A MODE OF ALL SETTINGS";
        if (it->action == reset_all_action)   return "ALL SETTINGS LIKE AT FIRST";
        return "";
    }
#if PRACTICE_ENABLE_LEVEL_RESET
    if (it->var == &gResetMode) {
        static const char *const sText[] = {
            "STARTS AGAIN RIGHT AWAY", "BACK TO THE LAST ENTRANCE",
            "PICK A STAR FIRST", "LOADS ALL ANEW, TAKES LONGER"
        };
        return sText[gResetMode & 3];
    }
#endif
    if ((it->var == &gPracPreset || it->var == &gStageRtaPreset || it->var == &sCustomMode)
        && *it->var) {
        return "OFF BRINGS YOUR SETTINGS BACK";
    }
    for (i = 0; i < N_HELP; i++) {
        if ((it->var != NULL) ? (sHelp[i].var == it->var)
                              : (it->enterPage != 0 && sHelp[i].page == it->enterPage)) {
            return sHelp[i].text;
        }
    }
    if (it->stype == STYPE_INT) return "HOLD LEFT OR RIGHT: FASTER";
    return "";
}

/* values end here, so the right arrow fits behind them */
#define VAL_R (MX_RIGHT - 12)

/* little arrows around the value under the cursor: Left/Right change it */
static void value_arrows(s32 w, s32 y, s32 left, s32 right) {
    s32 mid = ((gPgfxStyle == PGFX_STYLE_SM64) ? 224 - y : PGFX_SY(y) - 4) + 8;
    s32 i;
    for (i = 0; i < 5; i++) {
        if (left)  pgfx_box(VAL_R - w - 10 + i, mid - i, 1, 2 * i + 1, 255, 255, 255, 230);
        if (right) pgfx_box(VAL_R + 6 + 4 - i, mid - i, 1, 2 * i + 1, 255, 255, 255, 230);
    }
}

static void render_submenu(void) {
    s32 i, y;
    const SubItem *it;

    build_vis_list();

    for (i = 0; i < ROWS_VIS && (sSubScrollOff + i) < sVisCount; i++) {
        s32 idx = sSubScrollOff + i;
        s32 nameX, lead;
        const char *nm;

        it = sVisList[idx];
        y  = item_y(i);
        if (y < 20) break;

        if (it->stype == STYPE_HEADER) {
            s32 lx = MX_LEFT + pgfx_strw(it->name) + 4;
            gPgfxDim = 1;
            pgfx_str(MX_LEFT, y, it->name);
            gPgfxDim = 0;
            pgfx_box(lx, PGFX_SY(y) + 4, MX_RIGHT - lx, 1, 255, 255, 255, 70);
            continue;
        }

        /* indentation = the leading spaces of the name, two per level */
        lead = 0;
        nm = it->name;
        while (*nm == ' ') { nm++; lead++; }
        if (it->indent && lead < 2) lead = 2;
        nameX = ROW_X + lead * 6;

        if (idx == sSubCursor) menu_cursor(PANEL_X, PANEL_W, y);
        else                   gPgfxDim = item_is_off(it);
        pgfx_str(nameX, y, nm);

        /* value (right-aligned) */
        if (it->stype == STYPE_TOGGLE && it->var) {
            pgfx_str_r(VAL_R, y, *it->var ? "ON" : "OFF");
            if (idx == sSubCursor) value_arrows(pgfx_strw(*it->var ? "ON" : "OFF"), y, 1, 1);
        } else if (it->stype == STYPE_CYCLE && it->var && it->cycleLabels) {
            if (it->enterPage != 0 && *it->var == it->enterVal) {
                /* this value opens a sub-page: label + a ">" A-enter hint */
                pgfx_str_r(MX_RIGHT - PGFX_SP * 2, y, it->cycleLabels[*it->var]);
                pgfx_str_r(MX_RIGHT, y, ">");
            } else {
                pgfx_str_r(VAL_R, y, it->cycleLabels[*it->var]);
                if (idx == sSubCursor) value_arrows(pgfx_strw(it->cycleLabels[*it->var]), y, 1, 1);
            }
        } else if (it->stype == STYPE_INT && it->var) {
            s32 v = *it->var, w = gPgfxSP;
            pgfx_int_r(VAL_R, y, v);
            if (v < 0) { v = -v; w += gPgfxSP; }
            while (v > 9) { v /= 10; w += gPgfxSP; }
            if (idx == sSubCursor) value_arrows(w, y, *it->var > it->imin, *it->var < it->imax);
        } else if (it->stype == STYPE_ACTION) {
            pgfx_str_r(MX_RIGHT, y, (it == sConfirm) ? "SURE?" : "PRESS A");
        } else if (it->stype == STYPE_LABEL && it->enterPage != 0) {
            pgfx_str_r(MX_RIGHT, y, ">");   /* opens a sub-page */
        }
        gPgfxDim = 0;
    }

    menu_scrollbar(sSubScrollOff, ROWS_VIS, sVisCount, MY_ITEMS, MY_STEP);

    /* Footer: "APPLIED" for a moment after an A-apply, otherwise the help line */
    if (sApplyMsgTimer > 0) {
        menu_footer(sApplyMsg);
        sApplyMsgTimer--;
    } else if (sVisCount > 0) {
        menu_footer(sRunPick ? "B: DONE, THEN PICK A FILE" : item_help(sVisList[sSubCursor]));
    }
}

/* ---------------------------------------------------------------------------
   Level select render
   --------------------------------------------------------------------------- */
static void lvl_append_uint(char *b, s32 *i, s32 v) {
    char t[8];
    s32 n = 0;
    if (v == 0) t[n++] = '0';
    while (v > 0 && n < 7) { t[n++] = (char)('0' + v % 10); v /= 10; }
    while (n > 0) b[(*i)++] = t[--n];
}

static void render_levelsel(void) {
    static const s32 colX[2] = { LVL_COL0_X, LVL_COL1_X };
    s32 r, c, y, idx, row;
    const char *nm;

    lvl_fix_cursor();
    for (r = 0; r < LVL_VIS; r++) {
        row = sLvlScroll + r;
        y   = LVL_TOP - r * LVL_STEP;
        for (c = 0; c < LVL_COLS; c++) {
            idx = row * LVL_COLS + c;
            if (idx >= N_SEL) continue;
            if (idx == LVL_CUSTOM_IDX)      nm = "CUSTOM";
            else if (idx == LVL_OTHER_IDX)  nm = "OTHER >";
            else {
                nm = sLevels[idx].name;
                /* the wide MARIO 64 font keeps the short name where the long one is too long */
                if (gLevelFullNames && pgfx_strw(sLevelFull[idx]) <= 306 - (LVL_COL0_X + PGFX_SP + 7)) {
                    nm = sLevelFull[idx];
                }
            }
            if (sLvlCol == c && sLvlRow == row) {
                menu_cursor(colX[c] - 4, (LVL_COLS == 1) ? PANEL_W : 148, y);
            }
            pgfx_str(colX[c] + PGFX_SP + 7, y, nm);
        }
    }

    menu_scrollbar(sLvlScroll, LVL_VIS, LVL_ROWS_TOTAL, LVL_TOP, LVL_STEP);

    /* footer: on CUSTOM show the captured warp code, otherwise the controls */
    if (lvl_index() == LVL_CUSTOM_IDX) {
        if (sCustValid) {
            char buf[40];
            s32 i = 0;
            buf[i++] = 'L'; lvl_append_uint(buf, &i, sCustLevel);
            buf[i++] = ' '; buf[i++] = 'A'; lvl_append_uint(buf, &i, sCustArea);
            buf[i++] = ' '; buf[i++] = 'N'; lvl_append_uint(buf, &i, sCustNode);
            if (sCustArg) { buf[i++] = ' '; buf[i++] = 'G'; lvl_append_uint(buf, &i, sCustArg); }
            buf[i++] = ' '; buf[i++] = 'A'; buf[i++] = '='; buf[i++] = 'G'; buf[i++] = 'O';
            buf[i] = 0;
            menu_footer(buf);
        } else {
            menu_footer("HOLD Z TO COPY THIS PLACE");
        }
    } else {
#if PRACTICE_ENABLE_GHOSTS
        menu_footer(gGhostsEnabled ? "A: GO  B: CLOSE  R: GHOSTS" : "A: GO  B: CLOSE  R: MENU");
#else
        menu_footer("A: GO  B: CLOSE  R: MENU");
#endif
    }
}

/* ---------------------------------------------------------------------------
   Main render
   --------------------------------------------------------------------------- */
void practice_menu_render(void) {
    const char *headStr;
    if (!sOpen_flag) return;
    pgfx_apply_menu_style();   /* the whole menu uses the MENU font (not HUD) */
    /* menu text via the proven per-glyph path (game is paused; the
       sheet's 32-slot cache corrupted glyphs on the char-heavy menu pages) */
    gPgfxLegacyText = 1;

#if PRACTICE_ENABLE_HUD_REPOSITION
    if (sPage == PAGE_HUD_EDIT) {
        /* reposition editor: keep the game fully visible — just cursor + hints */
        pgfx_begin();
        hud_repos_render();
        pgfx_end();
        gPgfxLegacyText = 0;
        return;
    }
#endif

    pgfx_begin();
    pgfx_box(0, 0, 320, 240, 8, 12, 24, 200);   /* dims the whole picture */

    if (sPage == PAGE_CATEGORIES) {
        gPgfxForceWhite = 1;   /* Brand bleibt immer weiss */
        /* the tall MARIO 64 letters leave room for one line: the hint */
        if (gPgfxStyle != PGFX_STYLE_SM64) {
            static const char *const sTitle[] = {
                "ASCENSION DX", "MODE: STAR PRACTICE", "MODE: STAGE RTA", "MODE: CUSTOM"
            };
            const char *t = sTitle[gPresetOn & 3];
            pgfx_str((PRACTICE_SCREEN_W - pgfx_strw(t)) / 2, MY_TOP, t);
        }
        gPgfxForceWhite = 0;
        gPgfxDim = 1;
        pgfx_str((PRACTICE_SCREEN_W - pgfx_strw("R: LEVEL SELECT")) / 2, MY_TOP - ((gPgfxStyle == PGFX_STYLE_SM64) ? 8 : 14), "R: LEVEL SELECT");
        gPgfxDim = 0;
    }

    /* Page header, centered, with a line beneath it */
    if (sPage == PAGE_CATEGORIES)            headStr = NULL;
    else if (sPage == PAGE_SUBMENU)          headStr = sCatNames[sActiveCategory];
    else if (sPage == PAGE_MARIO)            headStr = "MARIO";
    else if (sPage == PAGE_EMBLEM)           headStr = "CAP LETTER";
    else if (sPage == PAGE_MUSIC)            headStr = "MUSIC";
    else if (sPage == PAGE_MENUCFG)          headStr = "MENU";
    else if (sPage == PAGE_VALUES_CUSTOM)    headStr = "CUSTOM SLOT";
    else if (sPage == PAGE_VALUES)           headStr = "MARIO VALUES";
    else if (sPage == PAGE_PRESETS)          headStr = "MODES";
    else if (sPage == PAGE_CHALLENGE)        headStr = "RUN MODE";
    else if (sPage == PAGE_INPUT)            headStr = "INPUTS";
    else if (sPage == PAGE_HUD_OTHER)        headStr = "GAME HUD";
    else if (sPage == PAGE_HUD_COLOR)        headStr = "FONT";
    else if (sPage == PAGE_CUST_HUD)         headStr = "STYLE";
    else if (sPage == PAGE_ID_COLOR)         headStr = "INPUT DISPLAY";
    else if (sPage == PAGE_MUTE_SOUNDS)      headStr = "MUTE SOUNDS";
    else if (sPage == PAGE_PETS)             headStr = "PETS AND ITEMS";
    else if (sPage == PAGE_STARCOL)          headStr = "STAR COLORS";
    else if (sPage == PAGE_COINS)            headStr = "COIN COLORS";
    else if (sPage == PAGE_COIN_Y)           headStr = "YELLOW COIN";
    else if (sPage == PAGE_COIN_B)           headStr = "BLUE COIN";
    else if (sPage == PAGE_COIN_R)           headStr = "RED COIN";
    else if (sPage == PAGE_MISC_TIMER)       headStr = "MISC TIMER";
#if PRACTICE_ENABLE_GHOSTS
    else if (sPage == PAGE_GHOST_MISCT)      headStr = "GHOST MISC";
    else if (sPage == PAGE_GHOST_BROWSE)     headStr = gb_header_str();
#endif
    else if (sPage == PAGE_LEVELSEL_OTH)     headStr = "OTHER WARPS";
    else                                     headStr = "LEVEL SELECT";
    if (headStr != NULL) {
        s32 hw = pgfx_strw(headStr) - (PGFX_SP - PGFX_CW);  /* ink width */
        pgfx_str((PRACTICE_SCREEN_W - hw) / 2, MY_TOP - 8, headStr);
    }
    pgfx_box(MX_LEFT, 49, MX_RIGHT - MX_LEFT, 1, 255, 255, 255, 110);
    if (gPgfxStyle != PGFX_STYLE_SM64) pgfx_box(MX_LEFT, 213, MX_RIGHT - MX_LEFT, 1, 255, 255, 255, 60);

    /* Content */
    if (sPage == PAGE_CATEGORIES) render_categories();
    else if (sPage == PAGE_LEVELSEL) render_levelsel();
    else if (sPage == PAGE_LEVELSEL_OTH) render_levelsel_other();
#if PRACTICE_ENABLE_GHOSTS
    else if (sPage == PAGE_GHOST_BROWSE) render_ghost_browse();
#endif
#if PRACTICE_ENABLE_VALUES
    else if (sPage == PAGE_VALUES_CUSTOM) values_custom_render();
#endif
    else render_submenu();   /* SUBMENU + all nested pages */

#if PRACTICE_ENABLE_TIMER
    /* the top-right timer in the menu mirrors the in-game timer -> HUD font
       (ONLY the timer; the rest of the menu stays on the MENU font). */
    pgfx_apply_hud_style();
    timer_render_menu();
    pgfx_apply_menu_style();
#endif

    pgfx_end();
    gPgfxLegacyText = 0;   /* back to the sheet path for gameplay text */
}

#endif

#endif /* PRACTICE_ROM (VANILLA-PURE translation-unit gate) */
