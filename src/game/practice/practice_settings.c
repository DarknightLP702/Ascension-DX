#include <ultra64.h>
#include "config.h"
#include "challenge.h"
/* VANILLA-PURE translation-unit gate: under PRACTICE_ROM=0 this whole file
   compiles to nothing so no practice symbol can leak into the pure base. */
#if PRACTICE_ROM
#if PRACTICE_ENABLE_SETTINGS

#include "practice_settings.h"
#include "practice_gfx.h"
#include "../game_init.h"
#include "../main.h"

#if PRACTICE_ENABLE_GHOSTS
#include "ghost.h"        /* gGhostBackend, ghost_mbx_submit, gMbx* (EMU settings) */
#include "ghost_mbx.h"    /* GMBX_CMD_SETSAVE / SETLOAD */
#include "ghost_records.h" /* EMU: the preset slot's storage */
#endif

#if PRACTICE_ENABLE_HUD_REPOSITION
#include "hud_reposition.h"
#endif
#if PRACTICE_ENABLE_VALUES
#include "values.h"
#endif
#if PRACTICE_ENABLE_SAVESTATES
#include "savestates.h"
#endif
#if PRACTICE_ENABLE_INPUT_DISPLAY
#include "input_display.h"
#endif
#if PRACTICE_ENABLE_HUD_CUSTOM
#include "hud_custom.h"
#endif
#if PRACTICE_ENABLE_SPEED_DISPLAY
#include "speed_display.h"
#endif
#if PRACTICE_ENABLE_ANGLE_DISPLAY
#include "angle_display.h"
#endif
#if PRACTICE_ENABLE_FRAME_COUNTER
#include "frame_counter.h"
#endif
#if PRACTICE_ENABLE_DUST_DISPLAY
#include "dust_display.h"
#endif
#if PRACTICE_ENABLE_LEVEL_RESET
#include "level_reset.h"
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
#if PRACTICE_ENABLE_MENU
#include "practice_menu.h"
#endif
#if PRACTICE_ENABLE_TIMER
#include "timer.h"
#endif
#include "savefile_edit.h"
#include "attempts.h"
#if PRACTICE_ENABLE_SOUND_MUTE
#include "sound_mute.h"
#endif
#if PRACTICE_ENABLE_GHOSTS
#include "ghost.h"
#endif

extern s8 gEepromProbe;
#if PRACTICE_ENABLE_MARIO_COLORS
extern s32 gMarioColorsHot;   /* mario_colors.c (hot mirror) */
#endif
#if PRACTICE_ENABLE_MISC_COLORS
extern s32 gMiscColorsHot;    /* misc_colors.c (hot mirror) */
#endif

/* byte 512 = 8-byte block 64: first block past the vanilla save data */
#define PSET_EEP_BLOCK  64
#define PSET_MAGIC      0x45564F4Cu   /* 'EVOL' */
#define PSET_VERSION    26            /* v26: + MA_PURPLESWITCH (v25: MA_CAPSWITCH + stage settings) */
#define PSET_BUF_SIZE   512           /* buffer size, multiple of 8 */
/* DX 1.3: bytes 0..383 are the format up to 1.2.5, with its checksum over exactly
   these bytes, so 1.2.x always reads its part of our blocks. If something beyond
   byte 383 is set, byte 5 = PSET_BIG_TAG (1.2.x ignores it and writes 0) and the
   tail follows, closed by its own checksum in the last two bytes. */
#define PSET_OLD_SIZE   384
#define PSET_BIG_TAG    8             /* 512 / 64 */
/* DX 1.4, single bytes in the tail; 0 = the default, as in older blocks */
#define PSET_TAIL_V15    432          /* DX 1.5, 16 bytes; older saves: all 0 */
#define PSET_TAIL_LRESET 448          /* 1 = L RESET off */
#define PSET_TAIL_POS    449          /* POS XYZ */
#define PSET_TAIL_PRESET 450          /* the mode that is on (gPresetOn) */
#define PSET_TAIL_FILE   451          /* save file a mode put aside (gSfOwn) */
#define PSET_CUSTOM_SLOT 2
#define PSET_HUD_SLOTS  32            /* reserved HUD-offset slots */

/* ---------------------------------------------------------------------------
   Serialized fields — ORDER IS THE FILE FORMAT. Append only; on layout
   changes bump PSET_VERSION (older blocks are then ignored -> defaults).
   Each entry is an s32 global stored as ONE byte (all values fit 0..255).
   --------------------------------------------------------------------------- */
static s32 *const sByteFields[] = {
#if PRACTICE_ENABLE_HUD_CUSTOM
    &gHudShowLives, &gHudShowCoins, &gHudShowStars, &gHudShowPower,
#endif
#if PRACTICE_ENABLE_INPUT_DISPLAY
    &gInputDisplayEnabled, &gStickValuesOn,
#endif
#if PRACTICE_ENABLE_SPEED_DISPLAY
    &gSpeedDisplayEnabled, &gSpeedDisplayLoc,
#endif
#if PRACTICE_ENABLE_ANGLE_DISPLAY
    &gAngleDisplayEnabled, &gAngleDisplayLoc,
#endif
#if PRACTICE_ENABLE_FRAME_COUNTER
    &gFrameCounterEnabled, &gLagCounterEnabled,
#endif
#if PRACTICE_ENABLE_DUST_DISPLAY
    &gDustDisplayEnabled,
#endif
#if PRACTICE_ENABLE_VALUES
    &gValAngleOn, &gValFSpeedOn, &gValFSpeedBind, &gValVSpeedOn, &gValVSpeedBind,
    &gValLagOn, &gValLagBind, &gValDustOn, &gValCustomOn, &gValWkOn,
    /* slot selectors (append-only; old saves default to 0 = OFF) */
    &gValFSpeedSel, &gValVSpeedSel, &gValLagSel,
#endif
#if PRACTICE_ENABLE_SAVESTATES
    &gSavestatesEnabled, &gSavestateLoadMethod, &gSaveSlot, &gLoadSlot,
#endif
#if PRACTICE_ENABLE_LEVEL_RESET
    &gResetMode,
#endif
#if PRACTICE_ENABLE_MENU
    &gAudioMode, &gMenuSound, &gMenuPlayback,
#endif
#if PRACTICE_ENABLE_SOUND_MUTE
    &gMuteEnabled, &gMuteSleep,
#endif
    &gDefCoinOn, &gDefCoinCount, &gDefRedOn, &gDefRedCount,
#if PRACTICE_ENABLE_MARIO_COLORS
    &gMarioCapEnabled, &gMarioCapR, &gMarioCapG, &gMarioCapB,
    &gMarioOvlEnabled, &gMarioOvlR, &gMarioOvlG, &gMarioOvlB,
    &gMarioGlvEnabled, &gMarioGlvR, &gMarioGlvG, &gMarioGlvB,
    &gMarioBotEnabled, &gMarioBotR, &gMarioBotG, &gMarioBotB,
    &gMarioSknEnabled, &gMarioSknR, &gMarioSknG, &gMarioSknB,
    &gMarioHarEnabled, &gMarioHarR, &gMarioHarG, &gMarioHarB,
    &gMarioPreset,
#endif
#if PRACTICE_ENABLE_MISC_COLORS
    &gStarColPreset, &gStarColR, &gStarColG, &gStarColB,
    &gCoinYPreset, &gCoinYR, &gCoinYG, &gCoinYB,
    &gCoinBPreset, &gCoinBR, &gCoinBG, &gCoinBB,
    &gCoinRPreset, &gCoinRR, &gCoinRG, &gCoinRB,
#endif
    &gHudColPreset,                 /* (war S32 gPgfxBig — Slot recycelt) */
    &gHudColR, &gHudColG, &gHudColB,   /* HUD COLOR (append-only list!) */
    /* INPUT-DISPLAY Farbgruppen (append-only!) */
    &gIdRingPreset, &gIdRingR, &gIdRingG, &gIdRingB,
    &gIdCapPreset,  &gIdCapR,  &gIdCapG,  &gIdCapB,
    &gIdBtnPreset,  &gIdBtnR,  &gIdBtnG,  &gIdBtnB,
    &gIdBFntPreset, &gIdBFntR, &gIdBFntG, &gIdBFntB,
    /* font style selector (append-only; old saves default to 0 = Clean) */
    &gPgfxFontStyle,
#if PRACTICE_ENABLE_TIMER
    &gTimerEnabled, &gTimerStopMode,
    /* Timer DISPLAY-Mode + MISC-Timer Per-Action-Toggles (append-only) */
    &gTimerDisplayMode,
    &gMiscAct[0],  &gMiscAct[1],  &gMiscAct[2],  &gMiscAct[3],
    &gMiscAct[4],  &gMiscAct[5],  &gMiscAct[6],  &gMiscAct[7],
    &gMiscAct[8],  &gMiscAct[9],  &gMiscAct[10], &gMiscAct[11],
    &gMiscAct[12], &gMiscAct[13], &gMiscAct[14], &gMiscAct[15],
    &gMiscAct[16], &gMiscAct[17], &gMiscAct[18], &gMiscAct[19],
    &gMiscAct[20], &gMiscAct[21], &gMiscAct[22], &gMiscAct[23],
    &gMiscAct[24], &gMiscAct[25], &gMiscAct[26], &gMiscAct[27],
    &gMiscAct[28], &gMiscAct[29],
    /* v25: MA_CAPSWITCH (append-only; old saves default to 0 = OFF) */
    &gMiscAct[30],
    /* v26: MA_PURPLESWITCH (append-only; old saves default to 0 = OFF) */
    &gMiscAct[31],
    &gFadeTimerOn, &gSectionTimerOn,
    /* REALTIMER toggle (append-only) */
    &gRealtimerOn,
    /* RTA TIMER toggle (append-only) */
    &gRtaTimerOn,
#endif
#if PRACTICE_ENABLE_CAP_EMBLEM
    /* cap emblem (letter + colors + flip) — append-only so it survives a
       reboot (the Mario presets set the cap letter, which must persist). */
    &gCapEmblemChar, &gCapEmblemPreset, &gCapEmblemR, &gCapEmblemG, &gCapEmblemB,
    &gCapEmblemBasePreset, &gCapEmblemBaseR, &gCapEmblemBaseG, &gCapEmblemBaseB,
    &gCapEmblemFlip,
#endif
#if PRACTICE_ENABLE_GHOSTS
    /* v18: ghost system (append-only). gGhostsEnabled defaults OFF.
       GMISCT = ghost misc-timer per-action display list (ALL + MA_COUNT acts). */
    &gGhostsEnabled, &gGhostSaveMode, &gGhostRaceRender, &gGhostBackend,
    &gGTimer, &gGLag, &gGSpeed, &gGWKFrames,
    &gGhostMiscAll,
    &gGhostMiscAct[0],  &gGhostMiscAct[1],  &gGhostMiscAct[2],  &gGhostMiscAct[3],
    &gGhostMiscAct[4],  &gGhostMiscAct[5],  &gGhostMiscAct[6],  &gGhostMiscAct[7],
    &gGhostMiscAct[8],  &gGhostMiscAct[9],  &gGhostMiscAct[10], &gGhostMiscAct[11],
    &gGhostMiscAct[12], &gGhostMiscAct[13], &gGhostMiscAct[14], &gGhostMiscAct[15],
    &gGhostMiscAct[16], &gGhostMiscAct[17], &gGhostMiscAct[18], &gGhostMiscAct[19],
    &gGhostMiscAct[20], &gGhostMiscAct[21], &gGhostMiscAct[22], &gGhostMiscAct[23],
    &gGhostMiscAct[24], &gGhostMiscAct[25], &gGhostMiscAct[26], &gGhostMiscAct[27],
    &gGhostMiscAct[28], &gGhostMiscAct[29],
    /* v25: gGhostMiscAct[30] for MA_CAPSWITCH */
    &gGhostMiscAct[30],
    &gGhostHud,   /* v20: GHOST HUD master toggle */
    &gGhostRecordOn, /* v21: RECORD GHOST sub-toggle */
    &gGhostSoundPitch, /* v22: GHOST SOUNDS (NORMAL/PITCH) */
    &gGhostReplayRender, /* v23: REPLAY RENDER (FULL/CONSOLE) */
#endif
    /* v25: STAGE settings — persist across ROM reset (append-only).
       Order matches sStagePtrs[] in savefile_edit.c. */
    &gStageSwitch, &gStageMoat, &gStageToad, &gStageDddSub, &gStageTtc,
    &gStageWdw, &gStageMips, &gStagePengu, &gStageDddManta, &gStageJrbMist,
    &gStageStarTxt, &gStageTxt, &gStageCannon,
};
#define N_BYTE_FIELDS (s32)(sizeof(sByteFields) / sizeof(sByteFields[0]))

#if PRACTICE_ENABLE_VALUES && PRACTICE_ENABLE_HUD_REPOSITION && PRACTICE_ENABLE_MARIO_COLORS
/* compile error once the block is full: header + style, fields, custom addresses,
   HUD slots, reserve tail; and the saved look has to fit the unused HUD slots */
typedef char PsetBlockFits[(9 + N_BYTE_FIELDS + VAL_CUSTOM_SLOTS * 4 + PSET_HUD_SLOTS * 4
                            + 12 + MARIO_GROUPS <= PSET_OLD_SIZE) ? 1 : -1];
/* HUD elements from HE_ATTEMPTS on keep their offsets past byte 383, because
   the saved look already sits in the HUD slots from 22 on */
typedef char PsetLookFits[(MARIO_CUSTOM_BYTES <= (PSET_HUD_SLOTS - HE_ATTEMPTS) * 4) ? 1 : -1];
typedef char PsetTailFits[(PSET_OLD_SIZE + (HE_COUNT - HE_ATTEMPTS) * 4 <= PSET_TAIL_V15
                          && PSET_TAIL_FILE + SF_OWN_SIZE <= PSET_BUF_SIZE - 2) ? 1 : -1];
#endif

static s32 pset_len(const u8 *buf) {
    return (buf[5] == PSET_BIG_TAG) ? PSET_BUF_SIZE : PSET_OLD_SIZE;
}

static u16 pset_checksum(const u8 *p, s32 n) {
    u16 sum = 0;
    s32 i;
    for (i = 0; i < n; i++) sum += p[i];
    return sum;
}

extern s32 gPracticeUkikiCap, gPracticeFollower, gPracticeHoldItem, gPracticeStarJump;   /* practice_menu.c */
extern s32 gPracticeKeepCap, gValFpsOn, gPetEmblemChar;

/* size tag and checksums, once everything else is in buf */
static void pset_seal(u8 *buf) {
    s32 i;
    u16 ck;
    buf[5] = 0;
    for (i = PSET_OLD_SIZE; i < PSET_BUF_SIZE - 2; i++) {
        if (buf[i] != 0) buf[5] = PSET_BIG_TAG;
    }
    ck = pset_checksum(buf + 8, PSET_OLD_SIZE - 8);
    buf[6] = (u8)(ck >> 8);
    buf[7] = (u8) ck;
    if (buf[5] == PSET_BIG_TAG) {
        ck = pset_checksum(buf + PSET_OLD_SIZE, PSET_BUF_SIZE - 2 - PSET_OLD_SIZE);
        buf[PSET_BUF_SIZE - 2] = (u8)(ck >> 8);
        buf[PSET_BUF_SIZE - 1] = (u8) ck;
    }
}

/* pack the live settings into buf (PSET_BUF_SIZE bytes) */
static void pset_pack(u8 *buf) {
    s32 i, n = 0;
#if PRACTICE_ENABLE_MARIO_COLORS && PRACTICE_ENABLE_HUD_REPOSITION
    s32 hudSpare;
#endif

    for (i = 0; i < PSET_BUF_SIZE; i++) buf[i] = 0;

    buf[n++] = (u8)(PSET_MAGIC >> 24);
    buf[n++] = (u8)(PSET_MAGIC >> 16);
    buf[n++] = (u8)(PSET_MAGIC >> 8);
    buf[n++] = (u8) PSET_MAGIC;
    buf[n++] = PSET_VERSION;
    buf[n++] = 0;
    n += 2;   /* checksum slot, filled last */

    buf[n++] = gPgfxStyle;

    for (i = 0; i < N_BYTE_FIELDS; i++) {
        buf[n++] = (u8) *sByteFields[i];
    }

#if PRACTICE_ENABLE_VALUES
    for (i = 0; i < VAL_CUSTOM_SLOTS; i++) {
        u32 a = values_custom_get_addr(i);
        buf[n++] = (u8)(a >> 24);
        buf[n++] = (u8)(a >> 16);
        buf[n++] = (u8)(a >> 8);
        buf[n++] = (u8) a;
    }
#endif

#if PRACTICE_ENABLE_HUD_REPOSITION
#if PRACTICE_ENABLE_MARIO_COLORS
    /* DX 1.1: the saved CUSTOM look lives in the unused HUD slots (written after
       the loop below), so the block keeps its size and layout */
    hudSpare = n + HE_ATTEMPTS * 4;
#endif
    for (i = 0; i < PSET_HUD_SLOTS; i++) {
        s16 x = (i < HE_ATTEMPTS) ? gHudOffX[i] : 0;
        s16 y = (i < HE_ATTEMPTS) ? gHudOffY[i] : 0;
        buf[n++] = (u8)((u16) x >> 8);
        buf[n++] = (u8) x;
        buf[n++] = (u8)((u16) y >> 8);
        buf[n++] = (u8) y;
    }
#endif

#if PRACTICE_ENABLE_MARIO_COLORS && PRACTICE_ENABLE_HUD_REPOSITION
    mario_custom_pack(buf + hudSpare);
#endif

    /* HUD-only font style — packed in the RESERVE tail (not in sByteFields) so it
       does not shift the custom/HUD-slot offsets; old saves have 0 here = Clean,
       so no version bump and existing settings survive. */
    buf[n++] = (u8) gPgfxHudStyle;

#if PRACTICE_ENABLE_GHOSTS
    /* Bug#2: FULL race-puppet transparency (reserve tail; default 0 = solid, so old
       saves read 0 here = the shipped look — no PSET_VERSION bump needed). */
    buf[n++] = (u8) gGhostFullTransp;
#endif

    /* DX 1.1, reserve tail as above: old saves read 0 = both off. */
    buf[n++] = (u8) gPracticeHoldItem;    /* 1.1 stored CAP IN HAND here: 1 = CAP */
    buf[n++] = (u8) gPracticeStarJump;
    buf[n++] = (u8) gPracticeFollower;
    buf[n++] = (u8) gPracticeUkikiCap;
    buf[n++] = (u8) gPracticeKeepCap;    /* DX 1.3 */
    buf[n++] = (u8) gValFpsOn;
    buf[n++] = (u8) gPetEmblemChar;
#if PRACTICE_ENABLE_MARIO_COLORS
    mario_shadow_pack(buf + n);          /* DX 1.2.3 */
    n += MARIO_GROUPS;
#endif
    buf[n++] = (u8) gAttemptsOn;         /* DX 1.3 */
    buf[n++] = (u8) !gPgfxOutline;       /* DX 1.4: 0 = on, also in older saves */
    buf[n++] = (u8) gLevelFullNames;

#if PRACTICE_ENABLE_HUD_REPOSITION
    n = PSET_OLD_SIZE;
    for (i = HE_ATTEMPTS; i < HE_COUNT; i++) {
        buf[n++] = (u8)((u16) gHudOffX[i] >> 8);
        buf[n++] = (u8) gHudOffX[i];
        buf[n++] = (u8)((u16) gHudOffY[i] >> 8);
        buf[n++] = (u8) gHudOffY[i];
    }
#endif
#if PRACTICE_ENABLE_LEVEL_RESET
    buf[PSET_TAIL_LRESET] = (u8) !gLResetEnabled;
#endif
#if PRACTICE_ENABLE_VALUES
    buf[PSET_TAIL_POS] = (u8) gValPosOn;
#endif
    {   /* DX 1.5: locked moves (one bit each), misc timers 32..34, START CAP,
           FIXED RNG, L + R */
        u16 bans = 0;
        u8 misc = 0;
        for (i = 0; i < BAN_COUNT; i++) bans |= (gBan[i] != 0) << i;
        for (i = 32; i < MA_COUNT; i++) misc |= (gMiscAct[i] != 0) << (i - 32);
        buf[PSET_TAIL_V15]     = (u8)(bans >> 8);
        buf[PSET_TAIL_V15 + 1] = (u8) bans;
        buf[PSET_TAIL_V15 + 2] = misc;
        buf[PSET_TAIL_V15 + 3] = (u8) gStageCap;
        buf[PSET_TAIL_V15 + 4] = (u8) gStageRng;
        buf[PSET_TAIL_V15 + 5] = (u8) gStageSeed;
        buf[PSET_TAIL_V15 + 6] = (u8) gLrAction;
        buf[PSET_TAIL_V15 + 7] = (u8) gStageSwim;
        buf[PSET_TAIL_V15 + 8] = (u8) gDoorReverse;
        buf[PSET_TAIL_V15 + 9] = (u8) !gRunSkin;   /* 0 = keep, the default */
    }
    pset_seal(buf);
    (void) n;
}

/* apply a valid settings block to the live globals */
static void pset_unpack(const u8 *buf) {
    s32 i, n = 8;

    gPgfxStyle = buf[n++];
    pgfx_set_style(gPgfxStyle);   /* clamps + rebuilds the glyph cache if needed */

    for (i = 0; i < N_BYTE_FIELDS; i++) {
        *sByteFields[i] = (s32) buf[n++];
    }
    pgfx_font_style_changed();   /* sync gPgfxStyle from loaded gPgfxFontStyle */

#if PRACTICE_ENABLE_VALUES
    for (i = 0; i < VAL_CUSTOM_SLOTS; i++) {
        u32 a = ((u32) buf[n] << 24) | ((u32) buf[n + 1] << 16)
              | ((u32) buf[n + 2] << 8) | (u32) buf[n + 3];
        n += 4;
        values_custom_set_addr(i, a);
    }
    /* re-derive on/bind from the loaded slot selectors (source of truth) */
    values_sel_sync();
#endif

#if PRACTICE_ENABLE_HUD_REPOSITION
#if PRACTICE_ENABLE_MARIO_COLORS
    mario_custom_unpack(buf + n + HE_ATTEMPTS * 4);
#endif
    for (i = 0; i < PSET_HUD_SLOTS; i++) {
        s16 x = (s16)(((u16) buf[n] << 8) | buf[n + 1]);
        s16 y = (s16)(((u16) buf[n + 2] << 8) | buf[n + 3]);
        n += 4;
        if (i < HE_ATTEMPTS) {
            gHudOffX[i] = x;
            gHudOffY[i] = y;
        }
    }
#endif

    /* HUD-only font style from the reserve tail (matches pset_pack). Old saves
       have 0 here = Clean. */
    gPgfxHudStyle = (s32) buf[n++];

#if PRACTICE_ENABLE_GHOSTS
    /* Bug#2: FULL race-puppet transparency from the reserve tail (matches pset_pack).
       Old saves have 0 here = solid, the shipped default. Clamp to the menu range. */
    gGhostFullTransp = (s32) buf[n++];
    if (gGhostFullTransp < 0)   gGhostFullTransp = 0;
    if (gGhostFullTransp > 224) gGhostFullTransp = 224;
#endif

    gPracticeHoldItem  = buf[n++];
    if (gPracticeHoldItem > 13) gPracticeHoldItem = 0;
    gPracticeStarJump  = buf[n++] == 1;
    gPracticeFollower  = buf[n++];
    if (gPracticeFollower > 7) gPracticeFollower = 0;
    gPracticeUkikiCap  = buf[n++];
    if (gPracticeUkikiCap > 2) gPracticeUkikiCap = 0;
    gPracticeKeepCap   = buf[n++] == 1;
    gValFpsOn          = buf[n++] == 1;
    gPetEmblemChar     = buf[n++];
    if (gPetEmblemChar > 36) gPetEmblemChar = 0;
#if PRACTICE_ENABLE_MARIO_COLORS
    mario_shadow_unpack(buf + n);
    n += MARIO_GROUPS;
#endif
    gAttemptsOn = buf[n++] == 1;
    gPgfxOutline = buf[n++] != 1;
    gLevelFullNames = buf[n++] == 1;

#if PRACTICE_ENABLE_HUD_REPOSITION
    n = PSET_OLD_SIZE;
    for (i = HE_ATTEMPTS; i < HE_COUNT; i++) {
        gHudOffX[i] = (s16)(((u16) buf[n] << 8) | buf[n + 1]);
        gHudOffY[i] = (s16)(((u16) buf[n + 2] << 8) | buf[n + 3]);
        n += 4;
    }
#endif

#if PRACTICE_ENABLE_LEVEL_RESET
    gLResetEnabled = buf[PSET_TAIL_LRESET] != 1;
#endif
#if PRACTICE_ENABLE_VALUES
    gValPosOn = buf[PSET_TAIL_POS] == 1;
#endif

    /* re-arm the color hot mirrors — this unpack may have changed color
       globals from a non-gameplay state (file select / preset load), where the
       menu-open apply path never runs. Both flags self-correct back to 0 on
       the next apply/update if everything is inactive. */
#if PRACTICE_ENABLE_MARIO_COLORS
    gMarioColorsHot = 1;
#endif
#if PRACTICE_ENABLE_MISC_COLORS
    gMiscColorsHot = 1;
#endif
#if PRACTICE_ENABLE_CAP_EMBLEM
    gCapEmblemHot = 1;   /* re-apply the restored cap letter/colors/flip */
#endif
    {   /* DX 1.5; a short (384 byte) block has none of it */
        s32 big = pset_len(buf) == PSET_BUF_SIZE;
        u16 bans = big ? (buf[PSET_TAIL_V15] << 8) | buf[PSET_TAIL_V15 + 1] : 0;
        u8 misc = big ? buf[PSET_TAIL_V15 + 2] : 0;

        for (i = 0; i < BAN_COUNT; i++) gBan[i] = (bans >> i) & 1;
        for (i = 32; i < MA_COUNT; i++) gMiscAct[i] = (misc >> (i - 32)) & 1;
        gStageCap = big ? buf[PSET_TAIL_V15 + 3] : 0;
        if (gStageCap > 3) gStageCap = 0;
        gStageRng = big && buf[PSET_TAIL_V15 + 4] == 1;
        gStageSeed = big ? buf[PSET_TAIL_V15 + 5] : 0;
        gLrAction = big ? buf[PSET_TAIL_V15 + 6] : 0;
        gStageSwim = big && buf[PSET_TAIL_V15 + 7] < 14 ? buf[PSET_TAIL_V15 + 7] : 0;
        gDoorReverse = big && buf[PSET_TAIL_V15 + 8] == 1;
        gRunSkin = !(big && buf[PSET_TAIL_V15 + 9] == 1);
        if (gLrAction > 5) gLrAction = 0;
    }
}

/* 1 = a good block. A missing or damaged tail is cleared, so every caller can
   treat buf as a full PSET_BUF_SIZE image. */
static s32 pset_valid(u8 *buf) {
    u32 magic = ((u32) buf[0] << 24) | ((u32) buf[1] << 16)
              | ((u32) buf[2] << 8) | (u32) buf[3];
    u16 ck = (u16)(((u16) buf[6] << 8) | buf[7]);
    s32 i;
    if (magic != PSET_MAGIC || buf[4] != PSET_VERSION
        || ck != pset_checksum(buf + 8, PSET_OLD_SIZE - 8)) return 0;
    ck = (u16)(((u16) buf[PSET_BUF_SIZE - 2] << 8) | buf[PSET_BUF_SIZE - 1]);
    if (buf[5] != PSET_BIG_TAG
        || ck != pset_checksum(buf + PSET_OLD_SIZE, PSET_BUF_SIZE - 2 - PSET_OLD_SIZE)) {
        buf[5] = 0;
        for (i = PSET_OLD_SIZE; i < PSET_BUF_SIZE; i++) buf[i] = 0;
    }
    return 1;
}

/* ---------------------------------------------------------------------------
   EEPROM I/O (block 64+, only on a 16K part)
   --------------------------------------------------------------------------- */
ALIGNED8 static u8 sPsetBuf[PSET_BUF_SIZE];

/* read a block into sPsetBuf; the tail only if there is one (12 ms per 8 bytes) */
static s32 pset_eep_read(s32 block, s32 tries) {
    s32 status;
    do {
        status = osEepromLongRead(&gSIEventMesgQueue, block, sPsetBuf, PSET_OLD_SIZE);
        if (status == 0 && sPsetBuf[5] == PSET_BIG_TAG) {
            status = osEepromLongRead(&gSIEventMesgQueue, block + PSET_OLD_SIZE / 8,
                                      sPsetBuf + PSET_OLD_SIZE, PSET_BUF_SIZE - PSET_OLD_SIZE);
        }
    } while (--tries > 0 && status != 0);
    return status;
}

static s32 sRunLock = 0;   /* run mode: nothing gets written */

s32 settings_save(void) {
    s32 status, tries;
    if (sRunLock) return 0;   /* run mode: what is stored stays the player's own */
    if (gEepromProbe != EEPROM_TYPE_16K) return 1;

    pset_pack(sPsetBuf);
    tries = 4;
    do {
        status = osEepromLongWrite(&gSIEventMesgQueue, PSET_EEP_BLOCK,
                                   sPsetBuf, pset_len(sPsetBuf));
    } while (--tries > 0 && status != 0);
    return (status == 0) ? 0 : 2;
}

/* ---------------------------------------------------------------------------
   Save policy: changes only mark the block dirty; the ONE write happens when
   the menu CLOSES — and only if the packed image actually differs from what
   is already stored (toggling something back and forth = no write).
   --------------------------------------------------------------------------- */
static s32 sDirty = 0;
ALIGNED8 static u8 sLastImage[PSET_BUF_SIZE];   /* last stored/loaded block */
ALIGNED8 static u8 sDefaults[PSET_BUF_SIZE];    /* boot defaults (pre-load) */
static u8 sPresetUsed[3];                       /* slot has a valid block */

/* ---------------------------------------------------------------------------
   Modes (STAR PRACTICE, STAGE RTA, CUSTOM): while one is on, the own settings wait in
   sOwn and come back when it goes off. The stored block always holds the own
   settings plus the number of the mode, so a reboot loses nothing either.
   --------------------------------------------------------------------------- */
s32 gPresetOn = 0;                              /* 0 none, else MODE_* */
static s32 sCustomWait = 0;                     /* CUSTOM was on, its slot is not read yet */
ALIGNED8 static u8 sOwn[PSET_BUF_SIZE];
ALIGNED8 static u8 sLive[PSET_BUF_SIZE];

/* sound and menu comfort are not part of the practice modes: they stay as they
   are (CUSTOM brings its own). STAGE RTA also needs the game's music. */
static s32 *const sSharedVars[] = {
    &gMenuSound, &gMenuPlayback, &gLevelFullNames,
    /* a challenge goes on in every practice mode */
    &gBan[0], &gBan[1], &gBan[2], &gBan[3], &gBan[4], &gBan[5], &gBan[6], &gBan[7], &gBan[8],
    &gRunSkin,
#define N_SHARED_RTA (4 + BAN_COUNT)
    &gAudioMode,
#if PRACTICE_ENABLE_SOUND_MUTE
    &gMuteEnabled, &gMuteSleep,
#endif
};
#define N_SHARED (s32)(sizeof(sSharedVars) / sizeof(sSharedVars[0]))
static s32 sShared[N_SHARED];

static void shared_keep(void) {
    s32 i;
    for (i = 0; i < N_SHARED; i++) sShared[i] = *sSharedVars[i];
}
static void shared_put(s32 mode) {
    s32 i, n = (mode == MODE_CUSTOM) ? 0 : (mode == MODE_RTA) ? N_SHARED_RTA : N_SHARED;
    for (i = 0; i < n; i++) *sSharedVars[i] = sShared[i];
}

/* The practice modes start from the defaults, the caller then sets what they want.
   CUSTOM is the stored slot. Returns 0 = ok. */
s32 settings_preset_begin(s32 which) {
    settings_preset_end();
    sCustomWait = 0;
    pset_pack(sOwn);
    if (which == MODE_CUSTOM) {
        if (!settings_preset_used(PSET_CUSTOM_SLOT)
            || settings_preset_load(PSET_CUSTOM_SLOT) != 0) return 1;
    } else {
        shared_keep();
        settings_apply_defaults();
        shared_put(which);
    }
    gPresetOn = which;
    return 0;
}

void settings_preset_end(void) {
    if (gPresetOn == 0) return;
    shared_keep();
    pset_unpack(sOwn);
    shared_put(gPresetOn);
    gPresetOn = 0;
}

/* the block to store */
static void settings_image(u8 *buf) {
    s32 i;
    if (gPresetOn == 0) {
        pset_pack(buf);
        if (!sCustomWait) return;
        buf[PSET_TAIL_PRESET] = MODE_CUSTOM;
        pset_seal(buf);
        return;
    }
    pset_pack(sLive);
    shared_keep();
    pset_unpack(sOwn);
    shared_put(gPresetOn);
    pset_pack(buf);
    pset_unpack(sLive);
    buf[PSET_TAIL_PRESET] = (u8) gPresetOn;
    for (i = 0; i < SF_OWN_SIZE; i++) buf[PSET_TAIL_FILE + i] = gSfOwn[i];
    pset_seal(buf);
}

/* RUN MODE plays like the original game: every setting at the factory value,
   only the challenge, pets, items and (if wanted) the Mario skin stay. Nothing is
   written to the EEPROM from here on. */
static void run_defaults(void) {
    static s32 *const sPetVars[] = {
        &gPracticeHoldItem, &gPracticeFollower, &gPracticeUkikiCap, &gPracticeKeepCap,
        &gPetEmblemChar, &gRunSkin,
        &gBan[0], &gBan[1], &gBan[2], &gBan[3], &gBan[4], &gBan[5], &gBan[6], &gBan[7], &gBan[8],
    };
    static s32 *const sSkinVars[] = {
#if PRACTICE_ENABLE_MARIO_COLORS
        &gMarioCapEnabled, &gMarioCapR, &gMarioCapG, &gMarioCapB,
        &gMarioOvlEnabled, &gMarioOvlR, &gMarioOvlG, &gMarioOvlB,
        &gMarioGlvEnabled, &gMarioGlvR, &gMarioGlvG, &gMarioGlvB,
        &gMarioBotEnabled, &gMarioBotR, &gMarioBotG, &gMarioBotB,
        &gMarioSknEnabled, &gMarioSknR, &gMarioSknG, &gMarioSknB,
        &gMarioHarEnabled, &gMarioHarR, &gMarioHarG, &gMarioHarB,
        &gMarioPreset, &gMarioShadow[0], &gMarioShadow[1], &gMarioShadow[2],
        &gMarioShadow[3], &gMarioShadow[4], &gMarioShadow[5],
#endif
#if PRACTICE_ENABLE_CAP_EMBLEM
        &gCapEmblemChar, &gCapEmblemPreset, &gCapEmblemR, &gCapEmblemG, &gCapEmblemB,
        &gCapEmblemBasePreset, &gCapEmblemBaseR, &gCapEmblemBaseG, &gCapEmblemBaseB,
        &gCapEmblemFlip,
#endif
    };
#define N_PET_VARS  (s32)(sizeof(sPetVars) / sizeof(sPetVars[0]))
#define N_SKIN_VARS (s32)(sizeof(sSkinVars) / sizeof(sSkinVars[0]))
    s32 pets[N_PET_VARS];
    s32 skin[N_SKIN_VARS];
    s32 i;

    for (i = 0; i < N_PET_VARS; i++) pets[i] = *sPetVars[i];
    for (i = 0; i < N_SKIN_VARS; i++) skin[i] = *sSkinVars[i];
    settings_apply_defaults();
    for (i = 0; i < N_PET_VARS; i++) *sPetVars[i] = pets[i];
    if (gRunSkin) {
        for (i = 0; i < N_SKIN_VARS; i++) *sSkinVars[i] = skin[i];
    }
#if PRACTICE_ENABLE_MARIO_COLORS
    gMarioColorsHot = 1;
#endif
#if PRACTICE_ENABLE_CAP_EMBLEM
    gCapEmblemHot = 1;
#endif
}

void settings_run_vanilla(void) {
    settings_preset_end();   /* a practice mode was on: its own settings back first */
    sRunLock = 1;
    sCustomWait = 0;
    run_defaults();
}

/* a stored block was read into sPsetBuf */
static void settings_loaded(void) {
    s32 i, which;
    for (i = 0; i < PSET_BUF_SIZE; i++) sLastImage[i] = sPsetBuf[i];
    which = sPsetBuf[PSET_TAIL_PRESET];
    pset_unpack(sPsetBuf);
    if (which == MODE_STAR || which == MODE_RTA) {
        for (i = 0; i < SF_OWN_SIZE; i++) gSfOwn[i] = sPsetBuf[PSET_TAIL_FILE + i];
        practice_menu_preset_config(which);
    }
    sCustomWait = which == MODE_CUSTOM;
    if (sRunLock) settings_run_vanilla();   /* the block came in late */
}

s32 settings_load(void) {
    if (gEepromProbe != EEPROM_TYPE_16K) return 1;
    if (pset_eep_read(PSET_EEP_BLOCK, 4) != 0) return 2;

    if (!pset_valid(sPsetBuf)) return 3;

    settings_loaded();
    return 0;
}

void settings_mark_dirty(void) {
    sDirty = 1;
}

static s32 img_equal(const u8 *a, const u8 *b) {
    s32 i;
    for (i = 0; i < PSET_BUF_SIZE; i++) {
        if (a[i] != b[i]) return 0;
    }
    return 1;
}

/* write the current settings to the main block IF dirty AND actually changed */
void settings_flush(void) {
    s32 i;
    if (!sDirty) return;
    sDirty = 0;

#if PRACTICE_EMU && PRACTICE_ENABLE_GHOSTS
    /* EMU build: persist via the PJ64 plugin bridge (<region>\SETTINGS.BIN). */
    settings_image(sPsetBuf);
    if (img_equal(sPsetBuf, sLastImage)) return;
    for (i = 0; i < PSET_BUF_SIZE; i++) sLastImage[i] = sPsetBuf[i];
    ghost_mbx_submit(GMBX_CMD_SETSAVE, (u32) sPsetBuf & 0x1FFFFFFFu, pset_len(sPsetBuf));
    return;
#else
    /* N64/console build: settings in EEPROM 16k. */
    if (gEepromProbe != EEPROM_TYPE_16K) return;

    settings_image(sPsetBuf);
    if (img_equal(sPsetBuf, sLastImage)) return;   /* nothing really changed */

    {
        s32 status, tries = 4;
        do {
            status = osEepromLongWrite(&gSIEventMesgQueue, PSET_EEP_BLOCK,
                                       sPsetBuf, pset_len(sPsetBuf));
        } while (--tries > 0 && status != 0);
        if (status == 0) {
            for (i = 0; i < PSET_BUF_SIZE; i++) sLastImage[i] = sPsetBuf[i];
        }
    }
#endif
}

/* ---------------------------------------------------------------------------
   Presets — 3 slots holding full settings images.
     A = store the current settings into the slot
     C-Up = load the slot (an EMPTY slot loads the boot defaults)
     Z 0.5s = clear the slot
   --------------------------------------------------------------------------- */
/* 16K EEPROM, 2048 bytes: vanilla save 0..511, main block 512..1023, CUSTOM
   preset (slot 2) 1472..1983. Slots 0/1 (832, 1152) are not offered by the menu
   and overlap the main block / each other, so they are never written. */
#define PSET_PRESET_BLOCK(i) (104 + (i) * 40)   /* bytes 832/1152/1472 (v7) */

#if PRACTICE_EMU && PRACTICE_ENABLE_GHOSTS
/* EMU build: one slot (CUSTOM), kept in a file by the plugin bridge. */
s32 settings_preset_used(s32 slot) {
    u8 *img = ghost_records_preset();
    (void) slot;
    return img != NULL && pset_valid(img);
}
#else
s32 settings_preset_used(s32 slot) {
    if (slot < 0 || slot > 2) return 0;
    return sPresetUsed[slot];
}
#endif

/* the menu's virtual RESET preset — back to the boot defaults (vanilla),
   exactly the image an empty preset slot would load. */
void settings_apply_defaults(void) {
#if PRACTICE_ENABLE_MARIO_COLORS
    mario_custom_remember();
#endif
    pset_unpack(sDefaults);
#if PRACTICE_ENABLE_CAP_EMBLEM
    /* the cap emblem (CUSTOMIZE > MARIO > ALPHA) is not part of the persisted
       settings block, so reset it back to the vanilla M here too — the PRESETS-tab
       "VANILLA" load (C-Up) should restore the cap letter/colours as well. */
    cap_emblem_reset();
#endif
}

#if PRACTICE_EMU && PRACTICE_ENABLE_GHOSTS
s32 settings_preset_save(s32 slot) {
    u8 *img = ghost_records_preset();
    (void) slot;
    if (img == NULL) return 2;
    pset_pack(img);
    ghost_records_preset_changed();
    return 0;
}

s32 settings_preset_load(s32 slot) {
    u8 *img = ghost_records_preset();
    (void) slot;
    if (img == NULL) return 2;          /* not read yet: change nothing */
    pset_unpack(pset_valid(img) ? img : sDefaults);
    return 0;
}

s32 settings_preset_clear(s32 slot) {
    u8 *img = ghost_records_preset();
    (void) slot;
    if (img == NULL) return 2;
    img[0] = 0;                         /* killing the magic is enough */
    ghost_records_preset_changed();
    return 0;
}
#else
s32 settings_preset_save(s32 slot) {
    s32 status, tries = 4;
    if (slot != PSET_CUSTOM_SLOT) return 1;
    if (gEepromProbe != EEPROM_TYPE_16K) return 1;
    pset_pack(sPsetBuf);
    do {
        status = osEepromLongWrite(&gSIEventMesgQueue, PSET_PRESET_BLOCK(slot),
                                   sPsetBuf, pset_len(sPsetBuf));
    } while (--tries > 0 && status != 0);
    if (status == 0) sPresetUsed[slot] = 1;
    return (status == 0) ? 0 : 2;
}

s32 settings_preset_load(s32 slot) {
    if (slot < 0 || slot > 2) return 1;
    if (sPresetUsed[slot] && gEepromProbe == EEPROM_TYPE_16K) {
        if (pset_eep_read(PSET_PRESET_BLOCK(slot), 4) == 0 && pset_valid(sPsetBuf)) {
            pset_unpack(sPsetBuf);
            return 0;
        }
    }
    /* empty (or unreadable) slot -> back to the boot defaults */
    pset_unpack(sDefaults);
    return 0;
}

s32 settings_preset_clear(s32 slot) {
    s32 status, tries = 4;
    ALIGNED8 static u8 zero[8];
    s32 i;
    if (slot != PSET_CUSTOM_SLOT) return 1;
    if (gEepromProbe != EEPROM_TYPE_16K) return 1;
    for (i = 0; i < 8; i++) zero[i] = 0;
    do {  /* killing the magic in the first 8 bytes is enough */
        status = osEepromLongWrite(&gSIEventMesgQueue, PSET_PRESET_BLOCK(slot), zero, 8);
    } while (--tries > 0 && status != 0);
    if (status == 0) sPresetUsed[slot] = 0;
    return (status == 0) ? 0 : 2;
}
#endif

#if PRACTICE_EMU && PRACTICE_ENABLE_GHOSTS
static s32 sEmuLoadPending = 0;   /* EMU: SETLOAD armed at boot, applied in _emu_tick */

/* EMU: apply the settings block once the plugin's SETLOAD has filled sPsetBuf.
   Called per frame from practice_main_update. */
void settings_emu_tick(void) {
    /* the CUSTOM slot is in another file, read a moment later */
    if (sCustomWait && ghost_records_preset() != NULL) settings_preset_begin(MODE_CUSTOM);
    if (!sEmuLoadPending) return;               /* only armed in the no-EEPROM path */
    if (gMbxState != 0) return;                 /* still loading */
    if (gMbxCmd == (s32) GMBX_CMD_SETLOAD && gMbxResult == 0 && pset_valid(sPsetBuf)) {
        settings_loaded();
    }
    sEmuLoadPending = 0;   /* no file / invalid -> keep boot defaults */
}
#endif

void settings_boot_tick(void) {
    static s32 sDone = 0;
    s32 i;
#if PRACTICE_DIAG_KILL
    (void) i; return;
#endif
    if (sDone) return;
    sDone = 1;

    /* snapshot the boot defaults BEFORE the stored settings overwrite them —
       loading an empty preset restores exactly this image */
    practice_menu_capture_defaults();
    pset_pack(sDefaults);
    for (i = 0; i < PSET_BUF_SIZE; i++) sLastImage[i] = sDefaults[i];

#if PRACTICE_EMU && PRACTICE_ENABLE_GHOSTS
    /* EMU build: load the settings block from <region>\SETTINGS.BIN via the plugin
       (async, applied in settings_emu_tick). */
    ghost_mbx_submit(GMBX_CMD_SETLOAD, (u32) sPsetBuf & 0x1FFFFFFFu, PSET_BUF_SIZE);
    sEmuLoadPending = 1;
    return;
#endif

    settings_load();

    /* probe the preset slots once */
    for (i = 0; i < 3; i++) {
        sPresetUsed[i] = 0;
        if (gEepromProbe == EEPROM_TYPE_16K) {
            if (pset_eep_read(PSET_PRESET_BLOCK(i), 2) == 0 && pset_valid(sPsetBuf)) sPresetUsed[i] = 1;
        }
    }
    if (sCustomWait) settings_preset_begin(MODE_CUSTOM);
}

#endif /* PRACTICE_ENABLE_SETTINGS */

#endif /* PRACTICE_ROM (VANILLA-PURE translation-unit gate) */
