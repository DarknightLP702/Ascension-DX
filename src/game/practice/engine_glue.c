#include "config.h"
/* VANILLA-PURE translation-unit gate: under PRACTICE_ROM=0 this whole file
   compiles to nothing so no practice symbol can leak into the pure base. */
#if PRACTICE_ROM

/* engine_glue.c
 *
 * Home of the practice<->engine glue that used to live INSIDE the vanilla
 * files src/game/level_update.c and src/game/mario.c:
 *
 *   1. the practice tail helpers (cancel-pending-warp, play-mode accessors,
 *      the LEVEL/WARP reset entry points) — moved here 1:1; they only touch
 *      non-static level_update globals (declared in level_update.h);
 *   2. full REPLACEMENT COPIES of the four per-frame functions that carried
 *      in-source hooks (basic_update, play_mode_normal, update_level,
 *      set_mario_action). The vanilla originals are hook-free again; the
 *      patch pipeline (tools/practice_hooks.py, kind="j" entry replace)
 *      redirects their first word to the practice_* copies below. The copies
 *      call the ORIGINAL names for everything else, so a patched callee
 *      (e.g. play_mode_normal out of update_level's switch, or basic_update
 *      through the sTransitionUpdate pointer) re-enters its own practice
 *      copy — the call chain is identical to the old source hooks.
 */

#include <ultra64.h>
#include "../../../include/sm64.h"
#include "../../../include/course_table.h"
#include "../../../include/level_table.h"
#include "../../../include/dialog_ids.h"
#include "../../../include/seq_ids.h"
#include "../../../include/model_ids.h"
#include "../../../include/behavior_data.h"      /* bhvStaticObject */
#include "../../../include/object_fields.h"
#include "../../audio/external.h"
#include "../level_update.h"
#include "../game_init.h"
#include "../area.h"
#include "pets.h"
#include "../../engine/surface_collision.h"   /* find_floor */
#include "level_reset.h"   /* entry-cam apply */
#include "attempts.h"
#include "../camera.h"
#include "../sound_init.h"
#include "../screen_transition.h"
#include "../save_file.h"
#include "../mario.h"
#include "../ingame_menu.h"
#include "../rumble_init.h"
#include "../object_helpers.h"
#include "../object_list_processor.h"
#include "../spawn_object.h"                    /* init_free_object_list, clear_object_lists */
#include "../../engine/surface_load.h"          /* clear_dynamic_surfaces */
#include "../../engine/math_util.h"             /* vec3f_set, vec3s_set */
#include "../../engine/graph_node.h"            /* geo_reset_object_node */
#include "../rendering_graph_node.h"          /* gCurGraphNodeObject */
#include "../mario_misc.h"                     /* geo_mario_head_rotation */
#include "../../../include/object_constants.h"  /* ACTIVE_FLAG_DEACTIVATED */
#include "practice_main.h"
#include "savestates.h"   /* cam_snapshot_apply + gCustomCam (CUSTOM warp camera) */
#if PRACTICE_ENABLE_TIMER
#include "timer.h"
#endif
#if PRACTICE_ENABLE_GHOSTS
#include "ghost.h"   /* ghost_notify_death (race death = LOSE on WARP_OP_DEATH) */
#endif
#if PRACTICE_ENABLE_MENU
#include "savefile_edit.h"
#endif
#if PRACTICE_ENABLE_FRAME_COUNTER
#include "frame_counter.h"
#endif
#if PRACTICE_ENABLE_HUD_CUSTOM
#include "hud_custom.h"
#endif
/* level_update.c's file-local play-mode / warp-type constants */
#define PLAY_MODE_NORMAL 0
#define PLAY_MODE_PAUSED 2
#define PLAY_MODE_CHANGE_AREA 3
#define PLAY_MODE_CHANGE_LEVEL 4
#define PLAY_MODE_FRAME_ADVANCE 5

#define WARP_TYPE_NOT_WARPING 0
#define WARP_TYPE_CHANGE_LEVEL 1
#define WARP_TYPE_CHANGE_AREA 2
#define WARP_TYPE_SAME_AREA 3

/* vanilla level_update.c functions without header prototypes (all non-static) */
extern u32 pressed_pause(void);
extern void set_play_mode(s16 playMode);
extern void warp_area(void);
extern void check_instant_warp(void);
extern void update_hud_values(void);
extern void initiate_painting_warp(void);
extern void initiate_delayed_warp(void);
extern s32 play_mode_normal(void);
extern s32 play_mode_paused(void);
extern s32 play_mode_change_area(void);
extern s32 play_mode_change_level(void);
extern s32 play_mode_frame_advance(void);

/* vanilla mario.c action-group helpers (de-static'd — byte-neutral) */
extern u32 set_mario_action_moving(struct MarioState *m, u32 action, u32 actionArg);
extern u32 set_mario_action_airborne(struct MarioState *m, u32 action, u32 actionArg);
extern u32 set_mario_action_submerged(struct MarioState *m, u32 action, u32 actionArg);
extern u32 set_mario_action_cutscene(struct MarioState *m, u32 action, u32 actionArg);

/* more vanilla level_update.c symbols without header prototypes (batch 3) */
extern void warp_credits(void);
extern void warp_level(void);
extern void init_mario_after_warp(void);
extern void init_door_warp(struct SpawnInfo *spawnInfo, u32 arg1);
extern void set_mario_initial_action(struct MarioState *m, u32 spawnType, u32 actionArg);
extern struct WarpNode *get_painting_warp_node(void);
extern void initiate_warp(s16 destLevel, s16 destArea, s16 destWarpNode, s32 arg3);
extern s16 music_changed_through_warp(s16 arg);
extern struct CreditsEntry sCreditsSequence[];
extern s8 sWarpCheckpointActive;
extern s8 gDebugLevelSelect;

/* practice-side helpers the copies call */
extern void area_reset_restore_if_armed(void);   /* area_reset.c */
extern void practice_mark_just_teleported(void); /* hook_shims.c */

/* practice globals (defined in practice_main.c) */
extern s32 gLakituCamHold;   /* pin the Lakitu-skip cam (no first-load snap) */
extern s32 gPracticeFastWarp;
extern s32 gPracticeFastAreaWarp;
extern s32 gPracticeFastWarpWhite;
extern s32 gPracticeInstantFullReset;
extern s32 gPracticeEntryNode;
extern const BehaviorScript bhvFadingWarp[];   /* (behavior_data.h) */
s32 gPracticeEntryWhite = 0;        /* Entry kam von einem UNSICHTBAREN
                                       Fading-Warp-Punkt -> L-Reset faded WEISS */
static s32 sPendingEntryWhite = 0;  /* am Warp-Arm gelatcht, am Spawn uebernommen */
extern s32 gPracticeEntryArg;
extern s32 gPracticeActPending;
extern s32 gPracticeActNum;

/* ------------------------------------------------------------------------ */
/* 1. Practice tail helpers — moved 1:1 out of level_update.c */
/* ------------------------------------------------------------------------ */

/* Read-only accessor for the practice SC64 debug watchdog (sc64_debug.c). */
s16 sc64_get_play_mode(void) {
    return sCurrPlayMode;
}

/* Practice ROM: act number to apply after load_area, before
   init_mario_after_warp — see the warp_level block in level_update.c. */
void practice_set_pending_act(s32 actNum) {
    gPracticeActPending = 1;
    gPracticeActNum     = actNum;
}

/* Practice ROM (SLEVEL reset): arm a warp checkpoint so the next full CHANGE_LEVEL
   reload SKIPS the act-select screen and drops straight into `act` — exactly like
   a death/sub-area respawn. gWarpCheckpoint + sWarpCheckpointActive mirror what the
   engine sets up on a normal sub-area entry, so lvl_set_current_level returns 0
   (no star selector) and loads the gameplay area directly. */
void practice_arm_act_checkpoint(s16 level, s16 area, s16 node, s32 act) {
    gCurrActNum               = (s16) act;
    gWarpCheckpoint.actNum    = (u8) act;
    gWarpCheckpoint.courseNum = (u8) gCurrCourseNum;
    gWarpCheckpoint.levelID   = (u8) level;
    gWarpCheckpoint.areaNum   = (u8) area;
    gWarpCheckpoint.warpNode  = (u8) node;
    gSavedCourseNum           = gCurrCourseNum;
    sWarpCheckpointActive     = TRUE;
}

/* Practice ROM: a savestate was loaded while a warp fade was running — cancel
   the pending delayed warp and the screen transition so the restored gameplay
   continues instead of warping away. Returns 1 if a warp was pending. */
s32 practice_cancel_pending_warp(void) {
    /* STRICTLY conditional: only a genuinely pending warp/fade gets cancelled.
       A plain savestate load (continuous, every held frame!) must NOT touch
       sWarpDest / the transitions — clobbering an in-flight CHANGE_AREA from
       an L-reset corrupted the camera/world state. */
    s32 had = (sDelayedWarpOp != WARP_OP_NONE)
           || (sCurrPlayMode == PLAY_MODE_CHANGE_LEVEL)
           || (sCurrPlayMode == PLAY_MODE_CHANGE_AREA)
           || (sWarpDest.type != WARP_TYPE_NOT_WARPING)   /* painting/initiate_warp */
           || (sTransitionTimer > 0);                     /* level_set_transition */
    if (!had) {
        return 0;
    }
    sDelayedWarpOp    = WARP_OP_NONE;
    sDelayedWarpTimer = 0;
    sWarpDest.type    = WARP_TYPE_NOT_WARPING;
    sTransitionTimer  = 0;
    sTransitionUpdate = NULL;
    sCurrPlayMode     = PLAY_MODE_NORMAL;   /* abort the level_set_transition wait */
    gWarpTransition.isActive       = FALSE;
    gWarpTransition.pauseRendering = FALSE;
    reset_transition_fade_timers();
    return 1;
}

/* play mode accessor for the practice code */
s32 practice_get_play_mode(void) {
    return sCurrPlayMode;
}

/* 1 while a level_set_transition hold is active (e.g. the -1 wait of the
   one-time intro textbox) — this is the EXACT game-freeze window; gDialogID
   outlives it by ~6 frames of box-close animation. */
s32 practice_level_transition_active(void) {
    return sTransitionTimer != 0;
}

/**
 * Practice ROM: force a full reload of the specified level/area with a
 * white fade-out transition, identical to entering via a painting.
 * Sets WARP_TYPE_CHANGE_LEVEL directly so the level scripts re-execute
 * from scratch (clear_objects, enemy/coin reinit, etc.).
 */
void practice_full_level_reset_to(s16 level, s16 area, s16 warpNode, s16 arg) {
    extern s32 gPracticeClearPlatform;

    gPracticeClearPlatform = 1;   /* every practice reload, see below */
    sWarpDest.type     = WARP_TYPE_CHANGE_LEVEL;
    sWarpDest.levelNum = level;
    sWarpDest.areaIdx  = area;
    sWarpDest.nodeId   = warpNode;
    sWarpDest.arg      = arg;   /* door-warp side flag: bit 0x2 spawns on the far side */
    fadeout_music(30);
    /* This stored rgb colours BOTH the (unavoidable) decompression load screen
       and the spawn fade that init_mario_after_warp plays afterwards (FROM
       transitions reuse the stored rgb). White for the main 15 courses (the
       Usamune run-start look); black for everything else — secret/bonus/Bowser/
       cap stages and the castle — so they match the game's normal black entry. */
    if ((COURSE_IS_MAIN_COURSE(gLevelToCourseNumTable[level - 1]) && area == 1)
        || level == LEVEL_TOTWC) {   /* TOTWC light-beam entrance = white */
        set_warp_transition_rgb(0xFF, 0xFF, 0xFF);
    } else {
        set_warp_transition_rgb(0x00, 0x00, 0x00);
    }
    reset_transition_fade_timers();
    level_set_transition(1, NULL);
}

void practice_full_level_reset(void) {
    practice_full_level_reset_to(gCurrLevelNum, gCurrAreaIndex, WARP_NODE_0A, 0);
}

/* Practice ROM: INSTANT in-level reset via WARP_TYPE_CHANGE_AREA.

   Unlike a full level reload this keeps the level segments loaded: warp_area
   (top of play_mode_normal next frame) just re-spawns the area's objects and
   rebuilds collision — NO MIO0 decompression, so there is no multi-frame load
   hitch ("Lag"), and gCurrentArea is never NULL during rendering so the screen
   is never blanked ("kein Schwarzes Bild"). Stays in the level loop, so the
   act/star selector never appears and gCurrActNum (the current star) is kept.

   The collected-object respawn data is rolled back in warp_area via
   area_reset_restore_if_armed (armed by the caller), so coins/enemies/blocks
   all come back fresh. init_mario_after_warp sees gPracticeFastAreaWarp and,
   if whiteFade is set, plays a white fade-in (LEVEL reset look); otherwise it
   uses the game's normal spawn fade for that entrance (WARP reset — e.g. the
   black star for secret-warp spawns). Either way it resets the fade counter so
   the transition is fully spammable without sometimes turning invisible.

   level_set_transition(1, NULL) freezes the game for a single frame so the old
   area does not keep updating after L is pressed; warp_area then reloads. */
void practice_fast_area_reset_to(s16 area, s16 warpNode, s16 arg, s16 whiteFade) {
    /* Default EVERY instant warp to NO full object-pool clear; reset_full_reload (L-reset
       LEVEL/WARP) re-asserts gPracticeInstantFullReset=1 AFTER this call. This makes the
       flag self-healing: a flag left set by a cancelled reset (e.g. a savestate load that
       aborted the queued warp) is wiped by the next fast warp, and ghost RACE/REPLAY
       restarts — which call here but never set the flag — can never run the pool clear. */
    gPracticeInstantFullReset = 0;
    {
        extern s32 gPracticeClearPlatform;
        gPracticeClearPlatform = 1;   /* ghost restarts and menu warps too */
    }
    sWarpDest.type     = WARP_TYPE_CHANGE_AREA;
    sWarpDest.levelNum = gCurrLevelNum;
    sWarpDest.areaIdx  = area;
    sWarpDest.nodeId   = warpNode;
    sWarpDest.arg      = arg;
    gPracticeFastAreaWarp  = 1;
    gPracticeFastWarpWhite = whiteFade;  /* 1 = white (level reset), 0 = default spawn fade (warp) */
    level_set_transition(1, NULL);
}

/* L-reset re-race spawn FX for a SAME-TRY race. That restart restores Mario in
   place (ghost_startstate_load) with NO warp, so it skips the normal L-reset's music
   restart + spawn fade. Replay them standalone: restart the current track from the top
   (CHANGE_AREA-style) and trigger a FROM-transition fade-in (white for the main area,
   black star elsewhere). MUST be called AFTER the StartState restore — the restore runs
   practice_cancel_pending_warp, which would otherwise kill a fade armed before it. */
void practice_race_respawn_fx(s32 white) {
    extern s16 gWarpTransDelay;   /* area.c — clear any leftover pre-transition delay */
    if (gCurrentArea != NULL) {
        u16 cur = get_current_background_music();
        if (cur != (u16) -1) play_music(SEQ_PLAYER_LEVEL, cur, 0);
    }
    reset_transition_fade_timers();   /* keep it spammable (rapid L) */
    gWarpTransDelay = 0;              /* render the fade NOW (no leftover pre-delay) */
    if (white) {
        set_warp_transition_rgb(0xFF, 0xFF, 0xFF);
        play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x10, 0xFF, 0xFF, 0xFF);
    } else {
        set_warp_transition_rgb(0x00, 0x00, 0x00);
        play_transition(WARP_TRANSITION_FADE_FROM_STAR, 0x10, 0x00, 0x00, 0x00);
    }
}

/* a RACE lets the PLAYER drive — so cancel any CAMERA cutscene the StartState
   restored (the recording's intro / spawn-pan, captured at frame 0 if the run's timer
   started during it). update_camera plays a cutscene instead of the normal mode while
   c->cutscene != 0, swallowing C-button input; clearing it hands camera control back so
   you can aim the cam from frame 1. Mario's spawn ANIMATION (his action) is separate and
   still plays; a REPLAY never calls this, keeping its cutscene for faithful playback. */
void practice_race_free_camera(void) {
    if (gCamera != NULL) gCamera->cutscene = 0;
}

/* M4.9 (Kaze byte-compensation): GATE predicate for draw_screen_borders — return non-zero
   to SUPPRESS the per-frame black-border FILL while RACING, reclaiming ~10 KB/frame of
   framebuffer write traffic to offset the race puppet. Safe: the render scissor excludes
   the border rows, so they stay black from the prior fill. Boot-safe: only reads the
   resident gGhostMode (= IDLE at boot -> returns 0 -> borders draw normally); no segment-2
   access. Wired via PRACTICE_GATE_DETOUR (practice_trampolines.s + practice_hooks.py). */
s32 practice_skip_screen_borders(void) {
    /* frames to KEEP filling after any full-framebuffer event (3 framebuffers + margin) */
    static s32 sBorderFill = 8;
#if PRACTICE_ENABLE_GHOSTS
    if (ghost_get_mode() == GHOST_RACING) return 1;   /* race: original aggressive reclaim */
#endif
    /* EXTREME-OPT: reclaim the per-frame ~10 KB black-border FILL vanilla-wide. The bar
       rows stay black on their own because every IN-LEVEL render scissor excludes them,
       so re-FILLing them each frame (draw_screen_borders, end_master_display_list) is pure
       wasted RDRAM write + RDP fill that contends with level geometry at the lag spots.
       SAFETY: suppress ONLY in real in-level gameplay (Mario spawned) — menus/title/
       file-select have no Mario and draw fullscreen, so their content would bleed into the
       bars. And re-fill for a few frames after any full-FB clear (warp fade / load gap),
       which can paint the bar rows with the fade colour, so all 3 framebuffers re-blacken
       before we suppress again. HW-VERIFY: warp fades (esp. white), pause, death/star-grab. */
    if (gMarioObject == NULL || gCurrentArea == NULL
        || gWarpTransition.isActive || gWarpTransition.pauseRendering) {
        sBorderFill = 8;
        return 0;   /* let draw_screen_borders run (re-blacken the bars) */
    }
    if (sBorderFill > 0) { sBorderFill--; return 0; }
    return 1;       /* steady in-level gameplay: bars already black -> skip the redundant fill */
}

/* GATE predicate (non-zero suppresses the victim) for KILLING the player Mario's
   DUST particles while racing — pure render cost traded for frames. Only the RACE
   CONSOLE++ preset drops them (CONSOLE/FULL keep particles). Wired as a GATE detour on
   spawn_particle (Mario-only). Boot-safe: reads only resident gGhostMode + gGhostRaceRender. */
s32 practice_race_particles_off(void) {
#if PRACTICE_ENABLE_GHOSTS
    extern s32 gGhostRaceRender;
    return (ghost_get_mode() == GHOST_RACING && gGhostRaceRender == GHOST_RENDER_CONSOLEPP);
#else
    return 0;
#endif
}

/* GATE predicate for KILLING the player Mario's ground SHADOW while racing. Only the
   RACE CONSOLE++ preset suppresses it; CONSOLE + FULL keep the normal shadow. GATE detour on
   create_shadow_player (Mario-only). Boot-safe (resident globals only). */
s32 practice_race_shadow_off(void) {
#if PRACTICE_ENABLE_GHOSTS
    extern s32 gGhostRaceRender;
    return (ghost_get_mode() == GHOST_RACING && gGhostRaceRender == GHOST_RENDER_CONSOLEPP);
#else
    return 0;
#endif
}


/* ------------------------------------------------------------------------ */
/* 2. Replacement copies — patched over the vanilla function entries */
/*    (vanilla body 1:1 + the practice logic at the exact same spots) */
/* ------------------------------------------------------------------------ */

/* DX settings (CUSTOMIZE > MARIO). Done from the practice segment because the
   vanilla game code has to stay byte-identical. */
extern s32 gPracticeHoldItem, gPracticeStarJump;   /* practice_menu.c */

static void practice_dx_before_objects(void) {
    if (gPracticeStarJump) {
        gSpecialTripleJump = TRUE;   /* cleared by the game on level change */
    }
}

/* HOLD ITEM is looks only. 1 = the cap, 2 = the cap in hand and one on the head (Mario's cap flags stay as they are, so
   damage, wing cap flight and cap-stealing enemies behave as usual), 3.. = a
   model that every level has loaded. A real held object always wins: the game
   only draws it, and only updates its throw position (HOLP), with the normal
   hand. */
Gfx *geo_switch_mario_hand_grab_pos(s32 callContext, struct GraphNode *b, Mat4 *mtx);

static struct Object sHoldDummy;   /* only the fields the renderer reads */

/* where a decoration goes: in the right hand, on Mario's right shoulder or on
   top of his head */
enum { SEAT_HAND, SEAT_SHOULDER, SEAT_HEAD };
/* how the hand carries it: open palm, closed fist */
enum { GRIP_OPEN, GRIP_FIST };

/* model (or pet), seat, grip, billboard (a flat sprite, kept on the camera's side
   of Mario), scale, offset from the hand or the head joint (quarter units:
   sideways, up, forward) */
static const struct {
    s16 model;
    s8 pet;
    u8 seat, grip, billboard;
    f32 scale;
    s16 x, y, z;
} sHoldModels[] = {
    { MODEL_STAR,       -1,          SEAT_HAND,     GRIP_OPEN, 0, 0.35f, -130,  40,  90 },
    { MODEL_1UP,        -1,          SEAT_HAND,     GRIP_FIST, 1, 0.70f,    0,   0,   0 },
    { MODEL_BOWSER_KEY, -1,          SEAT_HAND,     GRIP_FIST, 0, 0.16f,  -40,  40,  30 },
    { MODEL_RED_COIN,   -1,          SEAT_HAND,     GRIP_FIST, 1, 0.70f,    0,   0,   0 },
    { MODEL_NONE,       PET_PENGUIN, SEAT_SHOULDER, GRIP_FIST, 0, 0.40f, -145, -55,  -5 },
    { MODEL_NONE,       PET_UKIKI,   SEAT_SHOULDER, GRIP_FIST, 0, 0.45f, -145, -55,  -5 },
    { MODEL_NONE,       PET_MIPS,    SEAT_SHOULDER, GRIP_FIST, 0, 0.45f, -145, -55,  -5 },
    { MODEL_NONE,       PET_BOO,     SEAT_HAND,     GRIP_OPEN, 0, 0.22f, -140,  60, 110 },
    { MODEL_NONE,       PET_MOLE,    SEAT_HEAD,     GRIP_FIST, 0, 0.55f,    0, 265,   0 },
    { MODEL_NONE,       PET_BAT,     SEAT_HAND,     GRIP_OPEN, 0, 0.40f, -130,  40, 100 },
    { MODEL_NONE,       PET_OWL,     SEAT_SHOULDER, GRIP_FIST, 0, 0.30f, -145, -55,  -5 },
};

/* the decoration to draw, or -1: nothing chosen, a real object in the hand, or
   the model is not there */
static s32 practice_hold_index(void) {
    s32 i = gPracticeHoldItem - 3;

    if (i < 0 || i >= (s32) ARRAY_COUNT(sHoldModels)) {
        return -1;
    }
    /* a real object needs the hand; a rider on shoulder or head can stay */
    if (sHoldModels[i].seat == SEAT_HAND && gMarioStates[0].heldObj != NULL) {
        return -1;
    }
    if (sHoldModels[i].pet >= 0 && practice_pet_node(sHoldModels[i].pet) == NULL) {
        return -1;
    }
    return i;
}

/* stands in for the hand's held-object node function */
extern s32 gPracticeUkikiCap;

/* put around the model of the one decoration that is being drawn: the key lies
   flat along +x and is turned shaft down, flat side out; the star spins */
static struct GraphNodeRotation sHoldTurn;

/* A model starts with its shadow node. Whatever Mario carries goes without one:
   Mario's own is right there, and each costs a floor lookup and a blended quad. */
static struct GraphNode *practice_skip_shadow(struct GraphNode *node) {
    struct GraphNode *n = node;

    if (n != NULL && n->type == GRAPH_NODE_TYPE_START && n->children != NULL
        && n->children->next == n->children) {
        n = n->children;
    }
    return n != NULL && n->type == GRAPH_NODE_TYPE_SHADOW && n->children != NULL
           ? n->children : node;
}

/* point the dummy object at decoration i */
static void practice_fill_dummy(s32 i) {
    struct GraphNodeObject *gfx = &sHoldDummy.header.gfx;
    s32 pet = sHoldModels[i].pet;

    gfx->node.flags = GRAPH_RENDER_ACTIVE;
    if (pet >= 0) {
        gfx->sharedChild = practice_skip_shadow(practice_pet_node(pet));
        gfx->node.flags |= GRAPH_RENDER_HAS_ANIMATION;
        practice_pet_animate(gfx, pet, PET_STAND);
    } else {
        gfx->sharedChild = practice_skip_shadow(gLoadedGraphNodes[sHoldModels[i].model]);
        gfx->animInfo.curAnim = NULL;
        if ((sHoldModels[i].model == MODEL_BOWSER_KEY
             || sHoldModels[i].model == MODEL_STAR) && gfx->sharedChild != NULL) {
            Vec3s turn;

            if (sHoldModels[i].model == MODEL_STAR) {
                /* whirls fast and wobbles */
                vec3s_set(turn, (s16) (0x1400 * sins((u16) (gGlobalTimer * 0x0D00))),
                          (s16) (gGlobalTimer * 0x1C00),
                          (s16) (0x1400 * coss((u16) (gGlobalTimer * 0x0900))));
            } else {
                vec3s_set(turn, 0, 0x4000, -0x4000);
            }
            init_graph_node_rotation(NULL, &sHoldTurn, LAYER_OPAQUE, NULL, turn);
            /* only borrow the model as a child: its own links stay untouched */
            sHoldTurn.node.children = gfx->sharedChild;
            gfx->sharedChild = &sHoldTurn.node;
        }
    }
    vec3f_set(gfx->scale, sHoldModels[i].scale, sHoldModels[i].scale, sHoldModels[i].scale);
    sHoldDummy.oOpacity = 255;
    sHoldDummy.oAnimState = (gPracticeUkikiCap == PET_CAP_HEAD && pet == PET_UKIKI)
                            ? UKIKI_ANIM_STATE_CAP_ON : 0;
}

static Gfx *practice_hand_grab_pos(s32 callContext, struct GraphNode *b, Mat4 *mtx) {
    struct GraphNodeHeldObject *node = (struct GraphNodeHeldObject *) b;
    s32 i = practice_hold_index();

    if (i >= 0 && sHoldModels[i].seat == SEAT_HAND) {
        /* never call the game's function here: in the HELD_OBJ pass it would
           overwrite the HOLP with the position of the decoration */
        if (callContext == GEO_CONTEXT_RENDER) {
            practice_fill_dummy(i);
            if (sHoldModels[i].billboard) {
                /* around Mario's middle, a step towards the camera */
                struct MarioState *m = &gMarioStates[0];
                s16 a = atan2s(gLakituState.pos[2] - m->pos[2], gLakituState.pos[0] - m->pos[0])
                        - m->marioObj->header.gfx.angle[1];
                vec3s_set(node->translation, 160 + (s16)(sins(a) * 240.0f), 0,
                          (s16)(coss(a) * 240.0f));
            } else {
                vec3s_set(node->translation, sHoldModels[i].x, sHoldModels[i].y, sHoldModels[i].z);
            }
            node->objNode = &sHoldDummy;
        }
        return NULL;
    }
    return geo_switch_mario_hand_grab_pos(callContext, b, mtx);
}

/* Riders hang from Mario's head joint as extra held-object nodes: the renderer
   then draws them at the joint, upright, with their own animation. One node per
   head in Mario's graph (detail levels and cap variants). */
#define RIDER_NODES 24      /* two per head: decoration and flying follower */
/* the follower that sits on Mario's back while Mario flies, or NULL */
static struct Object *sBackRider;
static s32 follower_alive(void);
static struct GraphNodeRotation sBackTurn;   /* leans it onto Mario's back */
static struct GraphNodeHeldObject sRiders[RIDER_NODES];
static s32 sRiderCount;

static Gfx *practice_rider_pos(s32 callContext, struct GraphNode *b, UNUSED Mat4 *mtx) {
    struct GraphNodeHeldObject *node = (struct GraphNodeHeldObject *) b;

    if (callContext == GEO_CONTEXT_RENDER && node->playerIndex != 0) {
        node->objNode = gCurGraphNodeObject == &gMarioObject->header.gfx
                        && sBackRider != NULL && follower_alive() ? sBackRider : NULL;
        /* from the head joint, along Mario's own axes: back and up */
        vec3s_set(node->translation, 0, 10, -250);
    } else if (callContext == GEO_CONTEXT_RENDER) {
        s32 i = practice_hold_index();

        node->objNode = NULL;
        if (i >= 0 && sHoldModels[i].seat != SEAT_HAND && gMarioObject != NULL
            && gCurGraphNodeObject == &gMarioObject->header.gfx) {
            practice_fill_dummy(i);
            vec3s_set(node->translation, sHoldModels[i].x, sHoldModels[i].y, sHoldModels[i].z);
            node->objNode = &sHoldDummy;
        }
    }
    return NULL;
}

static void practice_seat_rider(struct GraphNode *joint) {
    struct GraphNode *child = joint->children;
    struct GraphNodeHeldObject *rider;
    Vec3s zero;
    s32 k;

    if (child != NULL) {
        do {
            if (child->type == GRAPH_NODE_TYPE_HELD_OBJ
                && (void *) ((struct GraphNodeHeldObject *) child)->fnNode.func
                       == (void *) practice_rider_pos) {
                sRiderCount += 2;
                return;                 /* already there */
            }
            child = child->next;
        } while (child != joint->children);
    }
    if (sRiderCount + 2 > RIDER_NODES) return;
    vec3s_set(zero, 0, 0, 0);
    for (k = 0; k < 2; k++) {
        rider = &sRiders[sRiderCount++];
        init_graph_node_held_object(NULL, rider, NULL, zero, (GraphNodeFunc) practice_rider_pos, k);
        geo_add_child(joint, &rider->fnNode.node);
    }
}

/* Mario's graph is rebuilt on every level load, and walking it takes 1.7 ms. So
   remember one hooked hand: a rebuilt graph has the game's function there again. */
static struct GraphNode *sHookRoot;
static struct GraphNodeHeldObject *sHookHand;

static void practice_hook_hands(struct GraphNode *first) {
    struct GraphNode *n = first;

    if (first == NULL) return;
    do {
        if (n->type == GRAPH_NODE_TYPE_GENERATED_LIST
            && (void *) ((struct GraphNodeGenerated *) n)->fnNode.func
                   == (void *) geo_mario_head_rotation
            && n->next->type == GRAPH_NODE_TYPE_ROTATION) {
            practice_seat_rider(n->next);      /* the joint right after it */
        }
        if (n->type == GRAPH_NODE_TYPE_HELD_OBJ) {
            struct GraphNodeHeldObject *held = (struct GraphNodeHeldObject *) n;
            if ((void *) held->fnNode.func == (void *) geo_switch_mario_hand_grab_pos) {
                held->fnNode.func = (GraphNodeFunc) practice_hand_grab_pos;
                sHookHand = held;
            }
        }
        practice_hook_hands(n->children);
        n = n->next;
    } while (n != first);
}

/* FOLLOWER (looks only): a creature that walks Mario's path a few steps behind,
   like the partner in the Pokemon games. It is a plain static object: no
   collision, no interaction. It does take one object slot while it is on. */
extern s32 gPracticeFollower, gPracticeUkikiCap, gPracticeKeepCap;   /* practice_menu.c */

#define FOLLOW_MARK   0x464F4C57
#define FOLLOW_CRUMBS 64
#define FOLLOW_GAP    220.0f

/* by gPracticeFollower - 1 */
static const struct {
    u8 pet;
    f32 scale;
    f32 hover;
    u8 beside;      /* flies next to Mario instead of following his path */
    f32 shell;      /* size of its mini shell */
    f32 seat;       /* how high it stands above the shell's own origin */
} sFollowers[] = {
    { PET_PENGUIN, 1.0f,   0.0f, 0 },
    { PET_UKIKI,   1.0f,   0.0f, 0, 0.7f, 29.0f },
    { PET_MIPS,    1.0f,   0.0f, 0, 0.7f, 29.0f },
    { PET_BOO,     0.45f, 70.0f, 0 },
    { PET_MOLE,    1.5f,   0.0f, 0, 0.9f, 60.0f },
    { PET_BAT,     0.8f, 110.0f, 1 },
    { PET_OWL,     0.55f, 90.0f, 0 },
};

static struct Object *sFollowObj;
static f32 sCrumb[FOLLOW_CRUMBS][3];
static s32 sCrumbHead, sCrumbCount;
static s32 sPlaced;     /* the follower has its start spot behind Mario */

/* the small shell a walker rides while Mario is on one; exists only meanwhile */
static struct Object *sMiniShell;

static s32 marked_alive(struct Object *o) {
    return o != NULL && o->activeFlags != ACTIVE_FLAG_DEACTIVATED
           && o->behavior == segmented_to_virtual(bhvStaticObject)
           && o->oHealth == FOLLOW_MARK;
}

static s32 follower_alive(void) {
    return marked_alive(sFollowObj);
}

static void mini_shell_remove(void) {
    if (marked_alive(sMiniShell)) obj_mark_for_deletion(sMiniShell);
    sMiniShell = NULL;
}

/* puts the shell under the follower; FALSE if there is no room for one */
static s32 mini_shell_place(struct Object *mario, f32 *pos, s16 pitch, s16 yaw,
                            f32 scale) {
    struct Object *o;

    if (!marked_alive(sMiniShell)) {
        sMiniShell = NULL;
        if (gFreeObjectList.next == NULL || gLoadedGraphNodes[MODEL_KOOPA_SHELL] == NULL) return FALSE;
        sMiniShell = spawn_object(mario, MODEL_KOOPA_SHELL, bhvStaticObject);
        if (sMiniShell == NULL) return FALSE;
        sMiniShell->oHealth = FOLLOW_MARK;
    }
    o = sMiniShell;
    o->header.gfx.areaIndex = mario->header.gfx.areaIndex;
    o->header.gfx.activeAreaIndex = mario->header.gfx.activeAreaIndex;
    o->oPosX = pos[0];
    o->oPosY = pos[1];
    o->oPosZ = pos[2];
    vec3f_set(o->header.gfx.pos, pos[0], pos[1], pos[2]);
    vec3s_set(o->header.gfx.angle, pitch, yaw, 0);
    vec3f_set(o->header.gfx.scale, scale, scale, scale);
    return TRUE;
}

/* A savestate or ghost start state holds a copy of the object pool, so it can
   bring back a follower whose model and animation are not loaded (any more).
   Drop every follower after a restore; the next frame spawns a fresh one. */
void practice_drop_followers(void) {
    s32 i;

    for (i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *o = &gObjectPool[i];

        if (o->activeFlags != ACTIVE_FLAG_DEACTIVATED && o->oHealth == FOLLOW_MARK) {
            o->header.gfx.sharedChild = NULL;
            o->header.gfx.animInfo.curAnim = NULL;
            obj_mark_for_deletion(o);
        }
    }
    sFollowObj = NULL;
    sMiniShell = NULL;
    sBackRider = NULL;
    sCrumbCount = 0;
}

static void practice_follower_update(void) {
    struct MarioState *m = gMarioState;
    s32 i = gPracticeFollower - 1;
    s32 k, moving = FALSE;
    f32 left = FOLLOW_GAP;
    f32 pos[3], prev[3], dx, dy, dz, d;
    struct Object *o;
    struct Surface *ground;
    f32 floorY;
    s32 move;
    s16 roll;
    s16 pitch;
    s32 riding, onShell;

    sBackRider = NULL;
    if (i < 0 || i >= (s32) ARRAY_COUNT(sFollowers) || m == NULL || m->marioObj == NULL
        || practice_pet_node(sFollowers[i].pet) == NULL) {
        if (follower_alive()) {
            obj_mark_for_deletion(sFollowObj);
        }
        mini_shell_remove();
        sFollowObj = NULL;
        sCrumbCount = 0;
        return;
    }

    /* Mario on a shell, on land or in the water: the walkers get a small one of
       their own, the penguin slides behind and flyers fly */
    riding = (m->action & ACT_FLAG_RIDING_SHELL) || m->action == ACT_WATER_SHELL_SWIMMING;
    onShell = riding && sFollowers[i].hover == 0.0f && sFollowers[i].pet != PET_PENGUIN;

    /* a new level or area, or a cleared object pool: the old path means nothing */
    {
        static s16 sLevel, sArea;

        if (!follower_alive() || gCurrLevelNum != sLevel || gCurrAreaIndex != sArea) {
            sLevel = gCurrLevelNum;
            sArea = gCurrAreaIndex;
            sCrumbCount = 0;
        }
    }

    /* drop a crumb whenever Mario has moved; start over after a warp */
    dx = m->pos[0] - sCrumb[sCrumbHead][0];
    dy = m->pos[1] - sCrumb[sCrumbHead][1];
    dz = m->pos[2] - sCrumb[sCrumbHead][2];
    d = dx * dx + dy * dy + dz * dz;
    if (sCrumbCount == 0 || d > 600.0f * 600.0f) {
        sCrumbCount = 1;
        sCrumbHead = 0;
        vec3f_set(sCrumb[0], m->pos[0], m->pos[1], m->pos[2]);
        sPlaced = FALSE;
    } else if (d > 8.0f * 8.0f) {
        sCrumbHead = (sCrumbHead + 1) % FOLLOW_CRUMBS;
        vec3f_set(sCrumb[sCrumbHead], m->pos[0], m->pos[1], m->pos[2]);
        if (sCrumbCount < FOLLOW_CRUMBS) sCrumbCount++;
        moving = TRUE;
    }

    /* The first time Mario is on the ground (he drops into most levels) the
       follower starts behind him, not inside him */
    if (!sPlaced && !(m->action & (ACT_FLAG_AIR | ACT_FLAG_SWIMMING))) {
        f32 bx = m->pos[0] - FOLLOW_GAP * sins(m->faceAngle[1]);
        f32 bz = m->pos[2] - FOLLOW_GAP * coss(m->faceAngle[1]);
        f32 by = find_floor(bx, m->pos[1] + 60.0f, bz, &ground);

        sPlaced = TRUE;
        if (ground != NULL && by > m->pos[1] - 100.0f) {
            vec3f_set(sCrumb[0], bx, by, bz);
            vec3f_set(sCrumb[1], m->pos[0], m->pos[1], m->pos[2]);
            sCrumbHead = 1;
            sCrumbCount = 2;
        }
    }

    /* walk back along the path until the gap is used up */
    vec3f_set(prev, m->pos[0], m->pos[1], m->pos[2]);
    vec3f_set(pos, prev[0], prev[1], prev[2]);
    for (k = 0; k < sCrumbCount; k++) {
        f32 *c = sCrumb[(sCrumbHead + FOLLOW_CRUMBS - k) % FOLLOW_CRUMBS];
        dx = c[0] - prev[0];
        dy = c[1] - prev[1];
        dz = c[2] - prev[2];
        d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d >= left && d > 0.0f) {
            vec3f_set(pos, prev[0] + dx * left / d, prev[1] + dy * left / d,
                      prev[2] + dz * left / d);
            left = 0.0f;
            break;
        }
        left -= d;
        vec3f_set(prev, c[0], c[1], c[2]);
        vec3f_set(pos, c[0], c[1], c[2]);
    }

    if (!follower_alive()) {
        if (gFreeObjectList.next == NULL) return;   /* full pool: spawn_object could hang */
        sFollowObj = spawn_object(m->marioObj, MODEL_NONE, bhvStaticObject);
        if (sFollowObj == NULL) return;
        sFollowObj->oHealth = FOLLOW_MARK;
        if (sMiniShell == sFollowObj) sMiniShell = NULL;   /* its slot, after a cleared pool */
    }
    o = sFollowObj;
    /* only objects of the current area are drawn: go along with Mario */
    o->header.gfx.areaIndex = m->marioObj->header.gfx.areaIndex;
    o->header.gfx.activeAreaIndex = m->marioObj->header.gfx.activeAreaIndex;
    if (sFollowers[i].beside) {
        /* off Mario's right shoulder, easing after him so turns look like flying */
        s16 yaw = m->faceAngle[1];
        f32 tx = m->pos[0] - 130.0f * coss(yaw);
        f32 tz = m->pos[2] + 130.0f * sins(yaw);
        f32 ex = tx - o->oPosX, ey = m->pos[1] - o->oHomeY, ez = tz - o->oPosZ;

        if (ex * ex + ey * ey + ez * ez > 600.0f * 600.0f) {   /* spawn or warp */
            o->oPosX = tx;
            o->oHomeY = m->pos[1];
            o->oPosZ = tz;
            ex = ey = ez = 0.0f;
        }
        pos[0] = o->oPosX + ex * 0.25f;
        pos[1] = o->oHomeY = o->oHomeY + ey * 0.25f;
        pos[2] = o->oPosZ + ez * 0.25f;
    }
    /* the only floor lookup of the frame: they are what costs time here */
    floorY = find_floor(pos[0], pos[1] + 60.0f, pos[2], &ground);
    /* Mario stands still: a walker left up in the air drops to the ground
       instead of hanging there */
    if (!moving && !riding && !sFollowers[i].beside && sFollowers[i].hover == 0.0f
        && !(m->action & (ACT_FLAG_AIR | ACT_FLAG_SWIMMING))) {
        if (ground != NULL && pos[1] > floorY) {
            pos[1] = o->oPosY - 25.0f > floorY ? o->oPosY - 25.0f : floorY;
        }
    }
    o->oAnimState = (gPracticeUkikiCap == PET_CAP_HEAD && sFollowers[i].pet == PET_UKIKI)
                    ? UKIKI_ANIM_STATE_CAP_ON : 0;
    o->oOpacity = 255;
    o->header.gfx.sharedChild = practice_pet_node(sFollowers[i].pet);
    move = moving && !onShell ? PET_WALK : PET_STAND;
    {
        static s16 sSlide;      /* frames the penguin stays on its belly */

        if (sFollowers[i].pet == PET_PENGUIN) {
            /* off the ground (jumping, falling, flying along Mario's path) */
            s32 airborne = pos[1] - floorY > 40.0f;

            if (gPlayer1Controller->buttonPressed & B_BUTTON) {
                sSlide = 24;
            }
            if (sSlide > 0) {
                sSlide--;
                move = PET_SLIDE;
            }
            /* and whenever Mario dives, goes down a slide or rides a shell */
            if (airborne || (m->action & ACT_FLAG_SWIMMING) || m->action == ACT_DIVE || m->action == ACT_DIVE_SLIDE
                || (m->action & (ACT_FLAG_BUTT_OR_STOMACH_SLIDE | ACT_FLAG_RIDING_SHELL))) {
                move = PET_SLIDE;
            }
        }
        /* Ukiki paddles all the time in the water, also on the spot */
        if (sFollowers[i].pet == PET_UKIKI && (m->action & ACT_FLAG_SWIMMING) && !onShell) {
            move = PET_WALK;
        }
        practice_pet_animate(&o->header.gfx, sFollowers[i].pet, move);
    }
    if (sFollowers[i].pet == PET_MOLE && moving && !onShell) {   /* no walk cycle: it hops */
        f32 hop = sins((u16)(gGlobalTimer * 0x1000));
        pos[1] += 35.0f * (hop < 0.0f ? -hop : hop);
    }
    if (sFollowers[i].hover > 0.0f) {   /* a flyer floats and bobs */
        pos[1] += sFollowers[i].hover + 12.0f * sins((u16)(gGlobalTimer * 0x500));
    }
    o->oPosX = pos[0];
    o->oPosY = pos[1];
    o->oPosZ = pos[2];
    o->oFaceAngleYaw = sFollowers[i].beside
        ? m->faceAngle[1] : atan2s(m->pos[2] - pos[2], m->pos[0] - pos[0]);
    /* Mario's path cuts through slopes and ledges: never go below the ground.
       The long ones (MIPS, a sliding penguin) also lean with the slope. */
    pitch = 0;
    if (ground != NULL) {
        f32 y = sFollowers[i].hover > 0.0f ? floorY + 40.0f : floorY;

        if (pos[1] <= y + 10.0f && ground->normal.y > 0.0f
            && (sFollowers[i].pet == PET_MIPS || move == PET_SLIDE || onShell)) {
            /* how far the ground rises per unit in walking direction */
            f32 rise = -(ground->normal.x * sins(o->oFaceAngleYaw)
                         + ground->normal.z * coss(o->oFaceAngleYaw)) / ground->normal.y;

            if (rise < 1.25f && rise > -1.25f) {
                pitch = -atan2s(80.0f, 80.0f * rise);
            }
        }
        if (pos[1] < y) pos[1] = y;
    }
    o->oPosY = pos[1];
    /* a swimming or flying penguin and a shell under water point where Mario points */
    if ((sFollowers[i].pet == PET_PENGUIN || onShell)
        && (m->action & ACT_FLAG_SWIMMING_OR_FLYING)) {
        pitch = m->marioObj->header.gfx.angle[0];
    }
    /* Ukiki has no swim animation: it runs while lying flat in the water */
    if (sFollowers[i].pet == PET_UKIKI && (m->action & ACT_FLAG_SWIMMING) && !onShell) {
        pitch = m->marioObj->header.gfx.angle[0] + 0x3000;
        pos[1] += 30.0f + 6.0f * sins((u16)(gGlobalTimer * 0x0C00));
    }
    roll = 0;
    {
        /* Mario backflips or side flips: the follower does one too */
        static s16 sFlip, sFlipSide;
        static u32 sLastAction;

        if (m->action != sLastAction
            && (m->action == ACT_BACKFLIP || m->action == ACT_SIDE_FLIP)) {
            sFlip = 20;
            sFlipSide = (m->action == ACT_SIDE_FLIP);
        }
        sLastAction = m->action;
        if (onShell) sFlip = 0;
        if (sFlip > 0) {
            s32 done = 20 - --sFlip;                /* 1..20 */
            s16 turn = (s16) (done * 0x10000 / 20);
            f32 half = 40.0f * sFollowers[i].scale; /* turn about the middle */

            pos[1] += 6.0f * done * (20 - done) / 5.0f + half * (1.0f - coss(turn));
            if (sFlipSide) roll = turn;
            else pitch = -turn;
        }
    }
    if (!onShell) {
        mini_shell_remove();
    } else if (mini_shell_place(m->marioObj, pos, pitch, o->oFaceAngleYaw,
                                sFollowers[i].shell)) {
        /* stand on top of it, also when it tilts; the shell has the shadow */
        f32 up = sFollowers[i].seat;

        pos[0] += up * sins(pitch) * sins(o->oFaceAngleYaw);
        pos[1] += up * coss(pitch);
        pos[2] += up * sins(pitch) * coss(o->oFaceAngleYaw);
        o->header.gfx.sharedChild = practice_skip_shadow(o->header.gfx.sharedChild);
    }
    vec3f_set(o->header.gfx.pos, pos[0], pos[1], pos[2]);
    vec3s_set(o->header.gfx.angle, pitch, o->oFaceAngleYaw, roll);
    vec3f_set(o->header.gfx.scale, sFollowers[i].scale, sFollowers[i].scale,
              sFollowers[i].scale);

    /* Mario flies or swims: who can do neither sits on Mario's back. The
       penguin keeps trailing behind on its belly, flyers keep flying, and
       Ukiki swims along in the water. */
    o->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    if (sFollowers[i].hover == 0.0f && sFollowers[i].pet != PET_PENGUIN && !onShell
        && (m->action == ACT_FLYING || m->action == ACT_FLYING_TRIPLE_JUMP
            || ((m->action & ACT_FLAG_SWIMMING)
                && sFollowers[i].pet != PET_UKIKI))) {   /* it swims along */
        f32 small = sFollowers[i].scale * 0.62f;

        vec3f_set(o->header.gfx.scale, small, small, small);
        practice_pet_animate(&o->header.gfx, sFollowers[i].pet, PET_STAND);
        /* holds on like a backpack: belly on Mario's back, head at the neck */
        if (o->header.gfx.sharedChild != NULL) {
            Vec3s lean;

            vec3s_set(lean, 0x3800, 0, 0);
            init_graph_node_rotation(NULL, &sBackTurn, LAYER_OPAQUE, NULL, lean);
            /* only borrow the model as a child: its own links stay untouched */
            sBackTurn.node.children = practice_skip_shadow(o->header.gfx.sharedChild);
            o->header.gfx.sharedChild = &sBackTurn.node;
        }
        /* drawn at the joint instead of on its own */
        o->header.gfx.node.flags &= ~GRAPH_RENDER_ACTIVE;
        sBackRider = o;
    }
}

static void practice_dx_after_objects(void) {
    struct MarioState *m = gMarioState;

    practice_pets_update(
        gPracticeHoldItem >= 3 && gPracticeHoldItem < 3 + (s32) ARRAY_COUNT(sHoldModels)
            ? sHoldModels[gPracticeHoldItem - 3].pet : -1,
        gPracticeFollower > 0 && gPracticeFollower <= (s32) ARRAY_COUNT(sFollowers)
            ? sFollowers[gPracticeFollower - 1].pet : -1,
        gPracticeUkikiCap);
    practice_follower_update();
    /* PET CAP: while a pet is around (held or following), it wears the cap and
       Mario goes without unless KEEP CAP is on (looks only) */
    if (gPracticeUkikiCap && !gPracticeKeepCap && m != NULL && (m->flags & MARIO_CAP_ON_HEAD)
        && (follower_alive()
            || (practice_hold_index() >= 0 && sHoldModels[practice_hold_index()].pet >= 0))) {
        m->marioBodyState->capState = MARIO_HAS_DEFAULT_CAP_OFF;
    }

    if ((gPracticeHoldItem >= 3 || sBackRider != NULL) && gLoadedGraphNodes != NULL) {
        struct GraphNode *root = gLoadedGraphNodes[MODEL_MARIO];

        if (root != sHookRoot || sHookHand == NULL
            || (void *) sHookHand->fnNode.func != (void *) practice_hand_grab_pos) {
            sHookRoot = root;
            sHookHand = NULL;
            sRiderCount = 0;
            practice_hook_hands(root);
        }
    }
    /* carry it on the open hand instead of a fist */
    if (practice_hold_index() >= 0 && sHoldModels[practice_hold_index()].grip == GRIP_OPEN
        && m != NULL
        && m->marioBodyState->handState == MARIO_HAND_FISTS) {
        m->marioBodyState->handState = MARIO_HAND_OPEN;
    }
    if ((gPracticeHoldItem == 1 || gPracticeHoldItem == 2) && m != NULL && m->heldObj == NULL
        && (m->flags & MARIO_CAP_ON_HEAD)) {
        struct MarioBodyState *body = m->marioBodyState;
        if (gPracticeHoldItem == 1) {
            body->capState = MARIO_HAS_DEFAULT_CAP_OFF;
        }
        body->handState = (m->flags & MARIO_WING_CAP) ? MARIO_HAND_HOLDING_WING_CAP
                                                      : MARIO_HAND_HOLDING_CAP;
    }
}

/* basic_update replacement (also reached through the sTransitionUpdate
   function pointer set by initiate_painting_warp — the pointer holds the
   ORIGINAL basic_update address whose patched entry jumps here). */
void practice_basic_update(UNUSED s16 *arg) {
    practice_dx_before_objects();
    area_update_objects();
    practice_dx_after_objects();
    update_hud_values();
    practice_main_update();

    if (gCurrentArea != NULL) {
        update_camera(gCurrentArea->camera);
    }
    practice_lakitu_cam_apply();   /* pin the Lakitu-skip cam after update_camera */
}

/* play_mode_normal replacement. */
s32 practice_play_mode_normal(void) {
    if (gCurrDemoInput != NULL) {
        print_intro_text();
        if (gPlayer1Controller->buttonPressed & END_DEMO) {
            level_trigger_warp(gMarioState,
                               gCurrLevelNum == LEVEL_PSS ? WARP_OP_DEMO_END : WARP_OP_DEMO_NEXT);
        } else if (!gWarpTransition.isActive && sDelayedWarpOp == WARP_OP_NONE
                   && (gPlayer1Controller->buttonPressed & START_BUTTON)) {
            level_trigger_warp(gMarioState, WARP_OP_DEMO_NEXT);
        }
    }

    warp_area();
    {
        /* Bug#4: detect a SAME-AREA instant warp (a SURFACE_INSTANT_WARP seam moves Mario
           with NO warp node and NO area change, so the reset tracker is blind to it) and
           record that landing spot as the live WARP-reset target. check_instant_warp runs
           before Mario's physics this frame, so ANY position change here is the warp. */
        f32 ipx = (gMarioState != NULL) ? gMarioState->pos[0] : 0.0f;
        f32 ipy = (gMarioState != NULL) ? gMarioState->pos[1] : 0.0f;
        f32 ipz = (gMarioState != NULL) ? gMarioState->pos[2] : 0.0f;
        s16 iArea = gCurrAreaIndex;
        check_instant_warp();
        if (gMarioState != NULL && gCurrAreaIndex == iArea
            && (gMarioState->pos[0] != ipx || gMarioState->pos[1] != ipy
                || gMarioState->pos[2] != ipz)) {
            practice_note_instant_warp();
        }
    }

    /* Practice menu pause: skip game logic while menu is open */
    practice_main_update();
    if (practice_is_paused()) {
        return 0;
    }

    if (sTimerRunning && gHudDisplay.timer < 17999) {
        gHudDisplay.timer++;
    }

    practice_dx_before_objects();
    FCELL(FC_OBJ, area_update_objects());   /* measure: behaviours + Mario + collision */
    practice_dx_after_objects();
    update_hud_values();
#if PRACTICE_ENABLE_HUD_CUSTOM
    hud_custom_apply();
#endif

    if (gCurrentArea != NULL) {
        update_camera(gCurrentArea->camera);
    }
    practice_lakitu_cam_apply();   /* pin the Lakitu-skip cam after update_camera */

    initiate_painting_warp();
    initiate_delayed_warp();

    /* If either initiate_painting_warp or initiate_delayed_warp initiated a
       warp, change play mode accordingly. */
    if (sCurrPlayMode == PLAY_MODE_NORMAL) {
        if (sWarpDest.type == WARP_TYPE_CHANGE_LEVEL) {
            set_play_mode(PLAY_MODE_CHANGE_LEVEL);
        } else if (sTransitionTimer != 0) {
            set_play_mode(PLAY_MODE_CHANGE_AREA);
        } else if (pressed_pause()) {
            lower_background_noise(1);
#if ENABLE_RUMBLE
            cancel_rumble();
#endif
            gCameraMovementFlags |= CAM_MOVE_PAUSE_SCREEN;
            set_play_mode(PLAY_MODE_PAUSED);
        }
    }

    return 0;
}

/* update_level replacement. The dispatch calls the ORIGINAL play-mode
   functions: play_mode_normal's patched entry re-routes into
   practice_play_mode_normal above (same for the frame-advance path).

   DELIBERATELY an if/else chain, NOT a switch: IDO compiles the dense
   vanilla switch into a jump table in this object's .rodata, and that
   table's HI16/LO16 section relocation got mis-resolved by the linker in
   one layout (resolved 0x30 past engine_glue's .rodata, into
   hud_reposition's string pool -> `jr` into ASCII "TIMER" = crash before
   boot finished). An if/else chain emits pure branches, no .rodata, so the
   fragile relocation class cannot exist here. Semantics are identical:
   sCurrPlayMode only ever holds 0/2/3/4/5 (set_play_mode + init_level). */
s32 practice_update_level(void) {
    s32 changeLevel;

    /* Practice: the menu freezes the ENTIRE game — including warp/fade
       transitions (play_mode_change_level/area counters) — so opening it
       mid-fade pauses the fade and gameplay resumes frame-exact on close. */
    if (practice_is_paused()) {
        return 0;
    }

    if (sCurrPlayMode == PLAY_MODE_NORMAL) {
        changeLevel = play_mode_normal();
    } else if (sCurrPlayMode == PLAY_MODE_PAUSED) {
        changeLevel = play_mode_paused();
    } else if (sCurrPlayMode == PLAY_MODE_CHANGE_AREA) {
        changeLevel = play_mode_change_area();
    } else if (sCurrPlayMode == PLAY_MODE_CHANGE_LEVEL) {
        changeLevel = play_mode_change_level();
    } else if (sCurrPlayMode == PLAY_MODE_FRAME_ADVANCE) {
        changeLevel = play_mode_frame_advance();
    } else {
        changeLevel = 0;   /* unreachable: vanilla leaves it uninitialized */
    }

    if (changeLevel) {
        reset_volume();
        enable_background_sound();
    }

    return changeLevel;
}

/* set_mario_action replacement (mario.c). */
u32 practice_set_mario_action(struct MarioState *m, u32 action, u32 actionArg) {
    switch (action & ACT_GROUP_MASK) {
        case ACT_GROUP_MOVING:
            action = set_mario_action_moving(m, action, actionArg);
            break;

        case ACT_GROUP_AIRBORNE:
            action = set_mario_action_airborne(m, action, actionArg);
            break;

        case ACT_GROUP_SUBMERGED:
            action = set_mario_action_submerged(m, action, actionArg);
            break;

        case ACT_GROUP_CUTSCENE:
            action = set_mario_action_cutscene(m, action, actionArg);
            break;
    }

    /* Resets the sound played flags, meaning Mario can play those sound types again. */
    m->flags &= ~(MARIO_ACTION_SOUND_PLAYED | MARIO_MARIO_SOUND_PLAYED);

    if (!(m->action & ACT_FLAG_AIR)) {
        m->flags &= ~MARIO_UNKNOWN_18;
    }

    /* Initialize the action information. */
    m->prevAction = m->action;
    m->action = action;
    m->actionArg = actionArg;
    m->actionState = 0;
    m->actionTimer = 0;


    return TRUE;
}

/* ------------------------------------------------------------------------ */
/* 3. — warp/boot path replacement copies (level_update.c) */
/*    Same contract as section 2: vanilla body 1:1 + the former in-source */
/*    practice hooks at the exact same spots. Vanilla switches are written */
/*    as if/else chains (jump-table guard, see practice_update_level). */
/* ------------------------------------------------------------------------ */

/* Practice OTHER-warp spawn points that vanilla areas lack (DDD area 2 above
   the sub deck, THI area 3 red-coin cave). Until batch 3 these were level-
   script rows — but the +0x20 script growth per level displaced the asset
   ROM offsets out of byte-parity with the pure build, so they are injected
   at RUNTIME now: a static ObjectWarpNode is linked into the area's node
   list once, and a fresh bhvSpinAirborneWarp object is spawned + bound on
   EVERY area (re)entry (area loads wipe the object pool). */
static struct ObjectWarpNode sPracticeWarpNodes[4];   /* DDD A2, THI A3, WDW A2, GROUNDS (lakitu) */

/* bhv = the warp-destination behaviour, which decides the SPAWN TYPE (get_mario_
   spawn_type / sWarpBhvSpawnTable): bhvSpinAirborneWarp -> pipe-emerge,
   bhvInstantActiveWarp -> spawn STANDING (ACT_IDLE). */
static void practice_inject_warp_node(struct ObjectWarpNode *slot, u8 id, u8 destLevel,
                                      u8 destArea, u8 destNode,
                                      s16 x, s16 y, s16 z, s16 yaw,
                                      const BehaviorScript *bhv) {
    struct ObjectWarpNode *n;
    struct Object *obj;

    obj = spawn_object_abs_with_rot(gMarioState->marioObj, 0, MODEL_NONE,
                                    bhv, x, y, z, 0, yaw, 0);
    if (obj == NULL) {
        return;
    }
    obj->oBhvParams = (u32) id << 16;   /* node id in bhv-param byte 2 (script style) */

    slot->node.id = id;
    slot->node.destLevel = destLevel;   /* + WARP_NO_CHECKPOINT (= 0) */
    slot->node.destArea = destArea;
    slot->node.destNode = destNode;
    slot->object = obj;                 /* bind directly (load_obj_warp_nodes ran already) */

    /* link once per level load; re-entries only respawn + rebind the object */
    for (n = gCurrentArea->warpNodes; n != NULL; n = n->next) {
        if (n == slot) {
            return;
        }
    }
    slot->next = gCurrentArea->warpNodes;
    gCurrentArea->warpNodes = slot;
}

/* load_level_init_text replacement (STAGE > TXT + intro-dialog timer). */
void practice_load_level_init_text(u32 arg) {
    s32 gotAchievement;
    s32 dialogID = gCurrentArea->dialog[arg];

    /* vanilla switch(dialogID) -> if/else (identical case set) */
    if (dialogID == DIALOG_129) {
        gotAchievement = save_file_get_flags() & SAVE_FLAG_HAVE_VANISH_CAP;
    } else if (dialogID == DIALOG_130) {
        gotAchievement = save_file_get_flags() & SAVE_FLAG_HAVE_METAL_CAP;
    } else if (dialogID == DIALOG_131) {
        gotAchievement = save_file_get_flags() & SAVE_FLAG_HAVE_WING_CAP;
    } else if (dialogID == (u8) DIALOG_NONE) {
        gotAchievement = TRUE;
    } else {
        gotAchievement =
            save_file_get_star_flags(gCurrSaveFileNum - 1, COURSE_NUM_TO_INDEX(gCurrCourseNum));
    }

#if PRACTICE_ENABLE_MENU
    /* STAGE > TXT: override the area-intro dialog (cap stages, course intros,
       Bowser-in-the-Dark-World, ...). ALWAYS = always show even if "achieved",
       NONE = never show. OFF/ONCE = vanilla. */
    if (dialogID != (u8) DIALOG_NONE) {
        if (gStageTxt == STAGE_TXT_ALWAYS) gotAchievement = FALSE;
        else if (gStageTxt == STAGE_TXT_NONE) gotAchievement = TRUE;
    }
#endif

    if (!gotAchievement) {
        level_set_transition(-1, NULL);
        create_dialog_box(dialogID);
    }
}

/* init_mario_after_warp replacement (bad-node fallback, entry capture,
   DEFINE/STAGE spawn application, fast-reset camera + fade handling). */
void practice_init_mario_after_warp(void) {
    struct ObjectWarpNode *spawnNode;
    u32 marioSpawnType;
    u32 doorArg = sWarpDest.arg;
    extern s32 gDoorReverseNext;
    extern const BehaviorScript bhvSpinAirborneWarp[];
    extern const BehaviorScript bhvInstantActiveWarp[];

    /* runtime spawn nodes for the practice OTHER warps (see helper above) */
    if (gCurrLevelNum == LEVEL_DDD && gCurrentArea != NULL && gCurrentArea->index == 2) {
        practice_inject_warp_node(&sPracticeWarpNodes[0], WARP_NODE_0A, LEVEL_DDD, 2, WARP_NODE_0A,
                                  -3071, -700, 0, 0x4000 /* 90 deg */, bhvSpinAirborneWarp);
    }
    if (gCurrLevelNum == LEVEL_THI && gCurrentArea != NULL && gCurrentArea->index == 3) {
        practice_inject_warp_node(&sPracticeWarpNodes[1], 0x1E, LEVEL_THI, 3, 0x1E,
                                  512, 1100, 1950, -0x8000 /* 180 deg */, bhvSpinAirborneWarp);
    }
    /* WDW TOWN: area 2 (downtown) has no spawn warp node — only the seamless
       INSTANT_WARP corridor from area 1, whose exit drops into a void. Spawn on the
       solid town floor at the user-captured spot; the scenario drains the water LOW. */
    if (gCurrLevelNum == LEVEL_WDW && gCurrentArea != NULL && gCurrentArea->index == 2) {
        practice_inject_warp_node(&sPracticeWarpNodes[2], WARP_NODE_0A, LEVEL_WDW, 2, WARP_NODE_0A,
                                  -1986, -1496, -3165, -0x4000 /* face -X, toward the town */, bhvSpinAirborneWarp);
    }
    /* LAKITU SKIP: spawn STANDING (bhvInstantActiveWarp -> ACT_IDLE) at the
       captured post-cutscene spot, facing the castle. practice_main.c then shows
       the intro textbox + pins the captured camera. */
    if (gPracticeScenario == PRACTICE_SCENARIO_LAKITU_SKIP
        && gCurrLevelNum == LEVEL_CASTLE_GROUNDS && gCurrentArea != NULL && gCurrentArea->index == 1) {
        practice_inject_warp_node(&sPracticeWarpNodes[3], 0x70, LEVEL_CASTLE_GROUNDS, 1, 0x70,
                                  -1328, 260, 4354, -0x8000 /* 180 deg, face the castle */, bhvInstantActiveWarp);
        /* pin the captured Lakitu-skip camera from the FIRST rendered frame so
           the initial warp-in has no camera snap, and so every L-reset resets the
           cam back to this standard pinned view. The textbox block in practice_main
           keeps it set; release clears it. */
        gLakituCamHold = 1;
    }

    spawnNode = area_get_warp_node(sWarpDest.nodeId);

    /* Practice: NEVER hard-crash on a bad warp target (custom menu warps!).
       Unknown node or node without a bound object -> fall back to 0x0A, then
       to the first node in the area that has an object. */
    if (spawnNode == NULL || spawnNode->object == NULL) {
        spawnNode = area_get_warp_node(WARP_NODE_0A);
    }
    if (spawnNode == NULL || spawnNode->object == NULL) {
        struct ObjectWarpNode *n;
        for (n = gCurrentArea->warpNodes; n != NULL; n = n->next) {
            if (n->object != NULL) { spawnNode = n; break; }
        }
    }

    /* STILL no spawn node with an object -> this area has none at all
       (INSTANT_WARP-only sub-area, e.g. SSL Eyerok arena = area 3). Dereferencing
       spawnNode->object (offset 0x04) on a NULL spawnNode is a VA=0x4 TLB-load
       fault = hard HW crash. Bail out instead. The WARP-reset path redirects such
       areas to the level entry (level_reset.c area_has_spawn_node), so this is a
       defensive last resort that should not be reached in normal play. */
    if (spawnNode == NULL || spawnNode->object == NULL) {
        return;
    }

    marioSpawnType = get_mario_spawn_type(spawnNode->object);

    if (gMarioState->action != ACT_UNINITIALIZED) {
        gPlayerSpawnInfos[0].startPos[0] = (s16) spawnNode->object->oPosX;
        gPlayerSpawnInfos[0].startPos[1] = (s16) spawnNode->object->oPosY;
        gPlayerSpawnInfos[0].startPos[2] = (s16) spawnNode->object->oPosZ;

        gPlayerSpawnInfos[0].startAngle[0] = 0;
        gPlayerSpawnInfos[0].startAngle[1] = spawnNode->object->oMoveAngleYaw;
        gPlayerSpawnInfos[0].startAngle[2] = 0;

        if (marioSpawnType == MARIO_SPAWN_DOOR_WARP) {
            /* REVERSE DOOR: side flag 1 <-> 2, for this spawn only */
            if (gDoorReverseNext > 0) {
                doorArg ^= (doorArg & 3) ? 3 : 2;
                gDoorReverseNext = 0;
            }
            init_door_warp(&gPlayerSpawnInfos[0], doorArg);
        }

        if (sWarpDest.type == WARP_TYPE_CHANGE_LEVEL || sWarpDest.type == WARP_TYPE_CHANGE_AREA) {
            gPlayerSpawnInfos[0].areaIndex = sWarpDest.areaIdx;
            load_mario_area();
        }

        /* Bug#4: a WARP-reset to a captured SAME-AREA instant-warp spot armed a one-shot
           spawn-position override. Apply it AFTER the node/door spawn was computed (and the
           area loaded) so Mario lands at the recorded instant-warp position instead of the
           node entrance. The area still loaded through a valid node, so spawnNode is sound. */
        {
            s16 wpYaw;
            f32 wpx, wpy, wpz;
            if (practice_warp_pt_take_override(&wpYaw, &wpx, &wpy, &wpz)) {
                gPlayerSpawnInfos[0].startPos[0]   = (s16) wpx;
                gPlayerSpawnInfos[0].startPos[1]   = (s16) wpy;
                gPlayerSpawnInfos[0].startPos[2]   = (s16) wpz;
                gPlayerSpawnInfos[0].startAngle[1] = wpYaw;
            } else {
                /* a genuine node warp / reset spawn supersedes any captured instant warp */
                practice_warp_pt_clear();
            }
        }

        init_mario();
        set_mario_initial_action(gMarioState, marioSpawnType, doorArg);

        /* detach Mario from any platform he was standing on. init_mario
           clears heldObj/riddenObj/usedObj but NOT marioObj->platform, and the
           area unload (unload_object) doesn't clear it either. On a CHANGE_AREA
           L-reset while standing ON a freed object (e.g. an Eyerok hand in the
           SSL pyramid-top arena) the stale pointer dangled at freed memory and
           the platform-displacement physics dereferenced it next frame -> HW
           crash (CHANGE_LEVEL re-decompresses over that memory, so it didn't
           crash there). A fresh spawn has no platform; it's re-detected at once. */
        if (gMarioState->marioObj != NULL) {
            gMarioState->marioObj->platform = NULL;
        }

        gMarioState->interactObj = spawnNode->object;
        gMarioState->usedObj = spawnNode->object;

        /* Practice: remember the node + side arg we actually entered through. */
        /* Spawned (possibly ON a teleporter — WARP-reset to an in-level warp):
           arm the "just arrived" suppression unconditionally. oInteractType is
           still 0 here (behaviors haven't run), so it can't be tested; the flag
           self-clears as soon as Mario isn't touching a warp, so it is harmless
           for every normal spawn. */
        practice_mark_just_teleported();
#if PRACTICE_ENABLE_MENU
        practice_define_apply();      /* DEFINE: forced coin / red-coin counters */
        stage_level_spawn_apply();    /* STAGE: runtime spawns (Pengu every act) */
#endif
        /* NOTE: the level-load stall is deliberately COUNTED now (Usamune model
           — the decompression time is part of the wall clock; e.g. DDD entry
           reads ~30 lag frames). Savestate/menu-write stalls are still skipped
           at their own call sites. */
        gPracticeEntryNode  = sWarpDest.nodeId;
        gPracticeEntryArg   = sWarpDest.arg;
        gPracticeEntryWhite = sPendingEntryWhite;   /* */
        sPendingEntryWhite  = 0;                    /* one-shot: nur DIESER Entry */
    }

    reset_camera(gCurrentArea->camera);
    /* CUSTOM warp: restore the captured camera STATE here — BEFORE the first
       update_camera — so the stateful behind-Mario/radial yaw continues from the
       correct value through the spawn animation (the cold reset_camera default
       resolves the wrong side). One-shot, gated on the target level+area. Custom
       warps are full CHANGE_LEVEL reloads, so the gPracticeFastAreaWarp camera
       handling below does NOT run and cannot override this. */
    if (gCustomCamPending && gCurrentArea != NULL
        && gCurrLevelNum == gCustomCamLevel && gCurrentArea->index == gCustomCamArea) {
        cam_snapshot_apply(&gCustomCam);
        gCustomCamPending = 0;
    }
    /* Practice fast reset: if the player reset while in C-Up/first-person (or any
       non-default camera mode), c->mode is still that mode and init_camera
       would preserve it (it does gLakituState.mode = c->mode) — leaving the cam
       stuck. Force the area's default mode so the reset cam is always clean.
       (Only for CHANGE_AREA practice resets; full reloads re-create the camera
       fresh, and normal warps are untouched.) */
    if (gPracticeFastAreaWarp && gCurrentArea->camera != NULL) {
        gCurrentArea->camera->mode = gCurrentArea->camera->defMode;
    }
    /* Painting-Exit + L-Reset im Schloss — der FIXED-Cam-ANKER
       (sFixedModeBasePosition, von Trigger-Zonen gesetzt) ist nach dem
       CHANGE_AREA-Reset stale -> Kamera schaut von einem alten Punkt
       ("uebel komisch"). Neutral hinter Marios Spawn seeden; die Zonen
       ueberschreiben ihn im naechsten update_camera-Frame, wo definiert.
       (Savestates restoren den Anker aus dem Snapshot — hier gibt's keinen.) */
    if (gPracticeFastAreaWarp && gMarioState != NULL
        && gCurrCourseNum == COURSE_NONE
        && marioSpawnType != MARIO_SPAWN_DOOR_WARP
        && gPracticeScenario != PRACTICE_SCENARIO_LAKITU_SKIP   /* lakitu cam is pinned */
        && !(gCurrLevelNum == LEVEL_CASTLE && gCurrentArea->index == 1)) {
        /* NUR Schloss/Hub — Kamera deterministisch hinter Marios Spawn
           (level_reset.c). In Kursen bleibt der bewaehrte
           reset_camera+init-Pfad unangetastet.
           TUER-Spawns (Basement-/Schluesseltueren) AUSGENOMMEN — dort sass
           die Kamera "in der Tuer" und fing sich erst spaeter; Tuer-Entries
           haben keine Seiten-Hysterese, Vanilla-Cam ist dort korrekt.
           SCHLOSS-LOBBY (LEVEL_CASTLE Area 1) AUSGENOMMEN. Der L-Reset
           reproduziert dort den LETZTEN Eingang (getrackt): PSS-Fall Node 0x20,
           PSS+Stern 0x26, SA-Stern 0x27, Painting-Return WF/JRB 0x32-35,
           Haupttuer 0x00/01. Jeder davon soll seine VANILLA-Kamera bekommen —
           das deterministische "hinter Mario" verdrehte die offene Lobby-Cam
           ("komisch gedreht beim Fall von oben"). Reine Vanilla-Cam (reset_
           camera + init_camera) ist hier korrekt, exakt wie bei den Tuer-Spawns,
           die das schon nutzen. Die Seiten-Hysterese-Fixe betreffen nur die
           GESCHLOSSENEN Raeume in Basement (Area 2) + Upstairs (Area 3), nicht
           die offene Lobby. */
        practice_entry_cam_apply();
    }
    sWarpDest.type = WARP_TYPE_NOT_WARPING;
    sDelayedWarpOp = WARP_OP_NONE;

    if (gPracticeFastAreaWarp && gPracticeFastWarpWhite) {
        /* LEVEL reset: white fade-in (the Usamune look). The level is already
           loaded (CHANGE_AREA, no decompression) so there is no black flash and
           no load hitch. Reset the fade counter first so a rapid re-reset always
           plays the full fade instead of continuing a leftover count (which made
           it sometimes invisible). */
        gPracticeFastAreaWarp = 0;
        reset_transition_fade_timers();
        set_warp_transition_rgb(0xFF, 0xFF, 0xFF);
        play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x10, 0xFF, 0xFF, 0xFF);
    } else {
        /* WARP reset (and LEVEL reset of a non-main-course) falls through here:
           use the game's normal spawn fade for this entrance — a star/circle.
           FROM transitions are EVEN types, so play_transition ignores the
           color args below and uses the STORED transition rgb; force it BLACK
           here so secret/bonus stages fade in black (not a leftover white), and
           reset the fade counter so it stays spammable. */
        if (gPracticeFastAreaWarp) {
            gPracticeFastAreaWarp = 0;
            reset_transition_fade_timers();
            /* TOTWC = weisser STERN (Licht-Strahl-Look, wie beim Reinladen).
               rgb weiss setzen -> der FLYING-Spawn unten nimmt FADE_FROM_STAR und
               die FROM-Transition faerbt ihn weiss. Alles andere = schwarz. */
            if (gCurrLevelNum == LEVEL_TOTWC) {
                set_warp_transition_rgb(0xFF, 0xFF, 0xFF);
            } else {
                set_warp_transition_rgb(0x00, 0x00, 0x00);
            }
        }
        /* vanilla switch(marioSpawnType) -> if/else (identical case set) */
        if (marioSpawnType == MARIO_SPAWN_UNKNOWN_03) {
            play_transition(WARP_TRANSITION_FADE_FROM_STAR, 0x10, 0x00, 0x00, 0x00);
        } else if (marioSpawnType == MARIO_SPAWN_DOOR_WARP) {
            play_transition(WARP_TRANSITION_FADE_FROM_CIRCLE, 0x10, 0x00, 0x00, 0x00);
        } else if (marioSpawnType == MARIO_SPAWN_TELEPORT) {
            play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x14, 0xFF, 0xFF, 0xFF);
        } else if (marioSpawnType == MARIO_SPAWN_SPIN_AIRBORNE) {
            play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x1A, 0xFF, 0xFF, 0xFF);
        } else if (marioSpawnType == MARIO_SPAWN_SPIN_AIRBORNE_CIRCLE) {
            play_transition(WARP_TRANSITION_FADE_FROM_CIRCLE, 0x10, 0x00, 0x00, 0x00);
        } else if (marioSpawnType == MARIO_SPAWN_UNKNOWN_27) {
            play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x10, 0x00, 0x00, 0x00);
        } else {
            play_transition(WARP_TRANSITION_FADE_FROM_STAR, 0x10, 0x00, 0x00, 0x00);
        }
    }

    if (gCurrDemoInput == NULL) {
        set_background_music(gCurrentArea->musicParam, gCurrentArea->musicParam2, 0);

        if (gMarioState->flags & MARIO_METAL_CAP) {
            play_cap_music(SEQUENCE_ARGS(4, SEQ_EVENT_METAL_CAP));
        }

        if (gMarioState->flags & (MARIO_VANISH_CAP | MARIO_WING_CAP)) {
            play_cap_music(SEQUENCE_ARGS(4, SEQ_EVENT_POWERUP));
        }

#if BUGFIX_KOOPA_RACE_MUSIC
        if (gCurrLevelNum == LEVEL_BOB
            && get_current_background_music() != SEQUENCE_ARGS(4, SEQ_LEVEL_SLIDE) && sTimerRunning) {
            play_music(SEQ_PLAYER_LEVEL, SEQUENCE_ARGS(4, SEQ_LEVEL_SLIDE), 0);
        }
#endif

        if (sWarpDest.levelNum == LEVEL_CASTLE && sWarpDest.areaIdx == 1
#ifndef VERSION_JP
            && (sWarpDest.nodeId == 31 || sWarpDest.nodeId == 32)
#else
            && sWarpDest.nodeId == 31
#endif
        ) {
            play_sound(SOUND_MENU_MARIO_CASTLE_WARP, gGlobalSoundSource);
        }

#ifndef VERSION_JP
        if (sWarpDest.levelNum == LEVEL_CASTLE_GROUNDS && sWarpDest.areaIdx == 1
            && (sWarpDest.nodeId == 7 || sWarpDest.nodeId == 10 || sWarpDest.nodeId == 20
                || sWarpDest.nodeId == 30)) {
            play_sound(SOUND_MENU_MARIO_CASTLE_WARP, gGlobalSoundSource);
        }
#endif
    }

#if PRACTICE_ENABLE_TIMER
    /* SECTION-off: restart the run on this warp re-entry frame (same point the
     * L-reset restart uses), so the timer resets for every warp incl. same-area
     * invisible warp points. SECTION-on keeps running (no-op). */
    timer_notify_warp_entry();
#endif
    attempts_spawned();
}

/* Mirror of the (memory.c-private) MemoryPool/MemoryBlock layout — sizeof must match
   struct MemoryPool (16 B: u32 totalSpace; ptr firstBlock; {ptr,u32} freeList). We
   re-init the object memory pool IN PLACE here instead of adding a helper to the vanilla
   memory.c — touching a vanilla TU shifts the binary and breaks the offset hooks. */
struct PMemBlock { struct PMemBlock *next; u32 size; };
struct PMemPool  { u32 totalSpace; struct PMemBlock *firstBlock; struct PMemBlock freeList; };

/* Re-init an EXISTING pool to "all free" over its own memory — NO main_pool_alloc, so no
   leak. (clear_objects' mem_pool_init bump-allocates a fresh pool every call with no free;
   it is only safe there because the level script brackets it in main_pool_push/pop_state.
   The standalone instant reset has no such bracket, so a raw mem_pool_init would leak
   ~0x820 B/reset and eventually collide with the decompressed assets = crash.) */
static void practice_obj_pool_reset(void) {
    struct PMemPool *pool = (struct PMemPool *) gObjectMemoryPool;
    struct PMemBlock *block;
    if (pool == NULL) {
        return;
    }
    pool->firstBlock = (struct PMemBlock *) ((u8 *) pool + sizeof(struct PMemPool));
    pool->freeList.next = pool->firstBlock;
    block = pool->firstBlock;
    block->next = NULL;
    block->size = pool->totalSpace;
}

/* INSTANT full-reset object clear: the one object-relevant step a CHANGE_LEVEL runs
   (clear_objects, via the re-executed level script) that the instant CHANGE_AREA path
   omits. Replicated here so an L-reset reloads enemies + object-provided collision
   (e.g. JRB bhvPillarBase solid surfaces, OBJ_LIST_SURFACE) + de-shelled koopas FRESH,
   WITHOUT the MIO0 decompress / black load screen. Identical to the engine
   clear_objects EXCEPT it re-inits the EXISTING gObjectMemoryPool in place
   (practice_obj_pool_reset, see above). Mario is re-spawned right after by
   init_mario_after_warp -> load_mario_area, so the NULL of gMarioObject here is
   harmless (same as CHANGE_LEVEL). */
void practice_clear_object_pool(void) {
    s32 i;
    struct ObjectNode *list;
    struct ObjectNode *node;
    struct Object *obj;
    gTHIWaterDrained = 0;
    gTimeStopState = 0;
    gMarioCurrentRoom = 0;
    for (i = 0; i < 60; i++) {
        gDoorAdjacentRooms[i][0] = 0;
        gDoorAdjacentRooms[i][1] = 0;
    }
    /* Unload EVERY object in EVERY list — including the cross-area orphans that the
       area-scoped unload_mario_area misses (the de-shelled BoB koopa, etc.) — via
       unload_object (this is the engine's own unload_objects_from_area MINUS the area
       filter). IMPORTANT: do NOT use clear_objects's geo_reset_object_node — it NULLs the
       gfx model AND re-parents the node to gObjParentGraphNode, which left respawned objects
       (signs/macro/special) UNRENDERED until the camera/position updated. unload_object
       detaches the render node exactly the way the proven OLD fast reset did, so respawns
       render instantly with no pop-in. (capture node->next before unload_object frees it.) */
    gObjectLists = gObjectListArray;
    for (i = 0; i < NUM_OBJ_LISTS; i++) {
        list = gObjectLists + i;
        node = list->next;
        while (node != list) {
            obj = (struct Object *) node;
            node = node->next;
            unload_object(obj);
        }
    }
    gMarioObject = NULL;
    practice_obj_pool_reset();   /* reclaim object-behaviour allocations (chain segments) */
    clear_dynamic_surfaces();
}

/* Set by every practice reset or warp, consumed by the reload that follows. JP never clears Mario's
   platform pointer on a reload, so the platform he stood on when resetting would
   push him right after spawning (spawning displacement, e.g. RR / BitDW). */
extern struct Object *gMarioPlatform;
s32 gPracticeClearPlatform = 0;

static void practice_drop_platform_after_reset(void) {
    if (gPracticeClearPlatform) {
        gPracticeClearPlatform = 0;
        gMarioPlatform = NULL;
    }
}

/* warp_area replacement (fast-reset respawn-data restore before load_area). */
void practice_warp_area(void) {
    if (sWarpDest.type != WARP_TYPE_NOT_WARPING) {
        if (sWarpDest.type == WARP_TYPE_CHANGE_AREA) {
            level_control_timer(TIMER_CONTROL_HIDE);
            /* Practice fast reset: restore the area's clean respawn data (so
               collected coins / dead enemies come back) immediately before the
               objects are re-spawned. No-op for ordinary sub-area warps. */
            area_reset_restore_if_armed();
            /* INSTANT FULL RESET (L-reset only; NOT ghost race/replay, which restore
               their own size-locked startstate): wipe the WHOLE object pool + dynamic
               surfaces so nothing from the pre-reset world survives. Runs BEFORE
               unload_mario_area: the clear empties the object lists, so unload_mario_area's
               per-object unload becomes a no-op (it still NULLs gCurrentArea + runs the
               area geo-unload) — this avoids DOUBLE-processing the area's objects
               (unload_object's geo-move THEN the clear's geo_reset), which crashed on the
               object-heavy main area. Mirrors CHANGE_LEVEL's clear_areas+clear_objects
               (mass-deactivate, no per-object unload) -> reload order. This is the missing
               clear_objects that made the old fast reset leave stale koopas / lost
               pillar collision. */
            if (gPracticeInstantFullReset) {
                gPracticeInstantFullReset = 0;
                practice_clear_object_pool();
            }
            unload_mario_area();
            load_area(sWarpDest.areaIdx);
        }

        practice_drop_platform_after_reset();
        init_mario_after_warp();
    }
}

/* warp_level replacement (pending-act override after load_area). */
void practice_warp_level(void) {
    gCurrLevelNum = sWarpDest.levelNum;

    level_control_timer(TIMER_CONTROL_HIDE);

    load_area(sWarpDest.areaIdx);

    /* Practice ROM: override gCurrActNum before init_mario_after_warp reads it.
       load_area runs lvl_init_from_save_file which sets gCurrActNum=0 from
       EEPROM; patching it here prevents the act selector from appearing on
       LEVEL/WARP resets while still allowing it for STAR-SEL resets. */
    if (gPracticeActPending) {
        gCurrActNum      = gPracticeActNum;
        gPracticeActPending = 0;
    }

    practice_drop_platform_after_reset();
    init_mario_after_warp();
}

/* initiate_painting_warp replacement (painting jump = XCAM timer notify). */
void practice_initiate_painting_warp(void) {
    if (gCurrentArea->paintingWarpNodes != NULL && gMarioState->floor != NULL) {
        struct WarpNode warpNode;
        struct WarpNode *pWarpNode = get_painting_warp_node();

        if (pWarpNode != NULL) {
            if (gMarioState->action & ACT_FLAG_INTANGIBLE) {
                play_painting_eject_sound();
            } else if (pWarpNode->id != 0) {
                warpNode = *pWarpNode;

                if (!(warpNode.destLevel & 0x80)) {
                    sWarpCheckpointActive = check_warp_checkpoint(&warpNode);
                }

                initiate_warp(warpNode.destLevel & 0x7F, warpNode.destArea, warpNode.destNode, 0);
                check_if_should_set_warp_checkpoint(&warpNode);

                play_transition_after_delay(WARP_TRANSITION_FADE_INTO_COLOR, 30, 255, 255, 255, 45);
                level_set_transition(74, basic_update);

                set_mario_action(gMarioState, ACT_DISAPPEARED, 0);

                gMarioState->marioObj->header.gfx.node.flags &= ~GRAPH_RENDER_ACTIVE;

                play_sound(SOUND_MENU_STAR_SOUND, gGlobalSoundSource);
                fadeout_music(398);
#if ENABLE_RUMBLE
                queue_rumble_data(80, 70);
                func_sh_8024C89C(1);
#endif
            }
        }
    }
}

/* level_trigger_warp replacement (FADE TIMER + hub/XCAM timer notifies).
   The vanilla switch(warpOp) is an if/else chain here (jump-table guard). */
s16 practice_level_trigger_warp(struct MarioState *m, s32 warpOp) {
    s32 val04 = TRUE;

    if (sDelayedWarpOp == WARP_OP_NONE) {
        m->invincTimer = -1;
        sDelayedWarpArg = 0;
        sDelayedWarpOp = warpOp;

        if (warpOp == WARP_OP_DEMO_NEXT || warpOp == WARP_OP_DEMO_END) {
            sDelayedWarpTimer = 20;
            sSourceWarpNodeId = WARP_NODE_SUCCESS;
            gSavedCourseNum = COURSE_NONE;
            val04 = FALSE;
            play_transition(WARP_TRANSITION_FADE_INTO_STAR, 0x14, 0x00, 0x00, 0x00);
        } else if (warpOp == WARP_OP_CREDITS_END) {
            sDelayedWarpTimer = 60;
            sSourceWarpNodeId = WARP_NODE_SUCCESS;
            val04 = FALSE;
            gSavedCourseNum = COURSE_NONE;
            play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 0x3C, 0x00, 0x00, 0x00);
        } else if (warpOp == WARP_OP_STAR_EXIT) {
            sDelayedWarpTimer = 32;
            sSourceWarpNodeId = WARP_NODE_SUCCESS;
            gSavedCourseNum = COURSE_NONE;
            play_transition(WARP_TRANSITION_FADE_INTO_MARIO, 0x20, 0x00, 0x00, 0x00);
        } else if (warpOp == WARP_OP_DEATH) {
            if (m->numLives == 0) {
                sDelayedWarpOp = WARP_OP_GAME_OVER;
            }
            sDelayedWarpTimer = 48;
            sSourceWarpNodeId = WARP_NODE_DEATH;
            play_transition(WARP_TRANSITION_FADE_INTO_BOWSER, 0x30, 0x00, 0x00, 0x00);
            play_sound(SOUND_MENU_BOWSER_LAUGH, gGlobalSoundSource);
#if PRACTICE_ENABLE_GHOSTS
            ghost_notify_death();   /* racing -> death = LOSE (warp stays armed for NO) */
#endif
        } else if (warpOp == WARP_OP_WARP_FLOOR) {
            sSourceWarpNodeId = WARP_NODE_WARP_FLOOR;
            if (area_get_warp_node(sSourceWarpNodeId) == NULL) {
                if (m->numLives == 0) {
                    sDelayedWarpOp = WARP_OP_GAME_OVER;
                } else {
                    sSourceWarpNodeId = WARP_NODE_DEATH;
                }
#if PRACTICE_ENABLE_GHOSTS
                ghost_notify_death();   /* a warp-floor with no node IS a death pit (Bowser void) */
#endif
            }
            sDelayedWarpTimer = 20;
            play_transition(WARP_TRANSITION_FADE_INTO_CIRCLE, 0x14, 0x00, 0x00, 0x00);
        } else if (warpOp == WARP_OP_UNKNOWN_01) { /* enter TotWC */
            sDelayedWarpTimer = 30;
            sSourceWarpNodeId = WARP_NODE_TOTWC;
            play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 0x1E, 0xFF, 0xFF, 0xFF);
#ifndef VERSION_JP
            play_sound(SOUND_MENU_STAR_SOUND, gGlobalSoundSource);
#endif
        } else if (warpOp == WARP_OP_UNKNOWN_02) { /* enter BBH */
            sDelayedWarpTimer = 30;
            sSourceWarpNodeId = (m->usedObj->oBhvParams & 0x00FF0000) >> 16;
            play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 0x1E, 0xFF, 0xFF, 0xFF);
        } else if (warpOp == WARP_OP_TELEPORT) {
            sDelayedWarpTimer = 20;
            sSourceWarpNodeId = (m->usedObj->oBhvParams & 0x00FF0000) >> 16;
            val04 = !music_changed_through_warp(sSourceWarpNodeId);
            /* DIES sind die unsichtbaren Warp-Punkte (TeleGrace-Klasse,
               vanilla faded sie weiss) -> Entry merkt sich WEISS fuer L-Reset */
            sPendingEntryWhite = 1;
            play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 0x14, 0xFF, 0xFF, 0xFF);
        } else if (warpOp == WARP_OP_WARP_DOOR) {
            sDelayedWarpTimer = 20;
            sDelayedWarpArg = m->actionArg;
            sSourceWarpNodeId = (m->usedObj->oBhvParams & 0x00FF0000) >> 16;
            val04 = !music_changed_through_warp(sSourceWarpNodeId);
            play_transition(WARP_TRANSITION_FADE_INTO_CIRCLE, 0x14, 0x00, 0x00, 0x00);
        } else if (warpOp == WARP_OP_WARP_OBJECT) {
            sDelayedWarpTimer = 20;
            sSourceWarpNodeId = (m->usedObj->oBhvParams & 0x00FF0000) >> 16;
            /* unsichtbarer Warp-Punkt (bhvFadingWarp, z.B. BoB-Shortcuts)
               -> der naechste Entry merkt sich WEISS fuer den L-Reset-Fade.
               Pipes & alles andere bleiben schwarz. */
            sPendingEntryWhite =
                (m->usedObj->behavior == segmented_to_virtual(bhvFadingWarp));
            val04 = !music_changed_through_warp(sSourceWarpNodeId);
            play_transition(WARP_TRANSITION_FADE_INTO_STAR, 0x14, 0x00, 0x00, 0x00);
        } else if (warpOp == WARP_OP_CREDITS_START) {
            sDelayedWarpTimer = 30;
            play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 0x1E, 0x00, 0x00, 0x00);
        } else if (warpOp == WARP_OP_CREDITS_NEXT) {
            if (gCurrCreditsEntry == &sCreditsSequence[0]) {
                sDelayedWarpTimer = 60;
                play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 0x3C, 0x00, 0x00, 0x00);
            } else {
                sDelayedWarpTimer = 20;
                play_transition(WARP_TRANSITION_FADE_INTO_COLOR, 0x14, 0x00, 0x00, 0x00);
            }
            val04 = FALSE;
        }

        if (val04 && gCurrDemoInput == NULL) {
            fadeout_music((3 * sDelayedWarpTimer / 2) * 8 - 2);
        }

#if PRACTICE_ENABLE_TIMER
        /* Fade timer: flash the run time on the frame the warp is triggered
         * (the fade-out start — this IS visible; the warp-execution frame is
         * hidden under the fade-in). Covers pyramid/slide/door/pipe + the
         * invisible fading warp points (all WARP_OP_WARP_OBJECT/FLOOR/...). */
        if (warpOp == WARP_OP_WARP_OBJECT || warpOp == WARP_OP_WARP_FLOOR
            || warpOp == WARP_OP_WARP_DOOR || warpOp == WARP_OP_TELEPORT) {
            /* Pass the op: the generic fade-FLASH still fires for all four (sub-area
               transitions), but the Bowser run-STOP inside is now gated to the EXIT
               warp (WARP_OBJECT) only — a WARP_FLOOR death-plane fall no longer
               finalizes + offers SAVE GHOST in BITDW/BITS. */
            timer_notify_fade(warpOp);
        }
#endif
    }

    return sDelayedWarpTimer;
}

/* init_level replacement (fast-warp 16-frame white fade-in). */
s32 practice_init_level(void) {
    s32 val4 = FALSE;

    set_play_mode(PLAY_MODE_NORMAL);

    sDelayedWarpOp = WARP_OP_NONE;
    sTransitionTimer = 0;
    D_80339EE0 = 0;
    gHudDisplay.flags = gCurrCreditsEntry == NULL ? HUD_DISPLAY_DEFAULT : HUD_DISPLAY_NONE;
    sTimerRunning = FALSE;

    if (sWarpDest.type != WARP_TYPE_NOT_WARPING) {
        if (sWarpDest.nodeId >= WARP_NODE_CREDITS_MIN) {
            warp_credits();
        } else {
            warp_level();
        }
    } else {
        if (gPlayerSpawnInfos[0].areaIndex >= 0) {
            load_mario_area();
            init_mario();
        }

        if (gCurrentArea != NULL) {
            reset_camera(gCurrentArea->camera);

            if (gCurrDemoInput != NULL) {
                set_mario_action(gMarioState, ACT_IDLE, 0);
            } else if (!gDebugLevelSelect) {
                if (gMarioState->action != ACT_UNINITIALIZED) {
                    if (save_file_exists(gCurrSaveFileNum - 1)) {
                        set_mario_action(gMarioState, ACT_IDLE, 0);
                    } else {
                        set_mario_action(gMarioState, ACT_INTRO_CUTSCENE, 0);
                        val4 = TRUE;
                    }
                }
            }
        }

        if (gPracticeFastWarp) {
            /* Practice reset: fade IN from the (white) transition colour set in
               practice_full_level_reset_to — the white load screen fades into
               the level, like the normal Usamune entry, no black. Start the fade
               counter fresh so it never continues a leftover count. */
            gPracticeFastWarp = 0;
            reset_transition_fade_timers();
            play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x10, 0xFF, 0xFF, 0xFF);
        } else if (val4) {
            play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 0x5A, 0xFF, 0xFF, 0xFF);
        } else {
            play_transition(WARP_TRANSITION_FADE_FROM_STAR, 0x10, 0xFF, 0xFF, 0xFF);
        }

        if (gCurrDemoInput == NULL) {
            set_background_music(gCurrentArea->musicParam, gCurrentArea->musicParam2, 0);
        }
    }
#if ENABLE_RUMBLE
    if (gCurrDemoInput == NULL) {
        cancel_rumble();
    }
#endif

    if (gMarioState->action == ACT_INTRO_CUTSCENE) {
        sound_banks_disable(SEQ_PLAYER_SFX, SOUND_BANKS_DISABLED_DURING_INTRO_CUTSCENE);
    }

    return 1;
}

#endif /* PRACTICE_ROM */
