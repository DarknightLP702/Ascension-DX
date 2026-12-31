#include "config.h"
#if PRACTICE_ROM

/* pets.c - permanently loaded pet models.
 *
 * The game only has a pet's model in memory while its level is loaded. Here the
 * chosen model is read from the ROM, and just the parts its geo
 * layout and animations use are copied into a fixed Expansion RAM pool. All
 * segmented pointers in the copy are rewritten to physical addresses, so it
 * works in every level. The game's own model data is never modified.
 */

#include <ultra64.h>
#include "sm64.h"
#include "model_ids.h"
#include "object_constants.h"
#include "segment_symbols.h"
#include "engine/geo_layout.h"
#include "engine/graph_node.h"
#include "game/decompress.h"
#include "game/memory.h"
#include "game/object_helpers.h"
#include "../../../actors/group1.h"     /* owl (Hoot) */
#include "../../../actors/group6.h"     /* Ukiki */
#include "../../../actors/group7.h"     /* penguin */
#include "../../../actors/group9.h"     /* Boo */
#include "../../../actors/group15.h"    /* MIPS */
#include "../../../actors/group17.h"    /* bat (Swoop) */
#include "../../../actors/common1.h"    /* Mario's loose cap */
#include "ghost.h"                      /* fixed Expansion RAM layout */
#include "pets.h"
#include "cap_emblem.h"


#define PET_SLOT_SIZE   (PET_POOL_SIZE / 2)     /* two slots: hand and follower */
/* load-time scratch: the ghost's tinted Mario copy, rebuilt when next needed */
#define TMP_DATA        (gGhostGroup0Copy + 0x00000)
#define TMP_GEO         (gGhostGroup0Copy + 0x20000)   /* a group unpacks to 98 KB */
#define TMP_PACKED      ((u8 *) PET_TMP_PACKED)        /* sm64.ld checks the groups fit */

/* frames to wait before overwriting a slot: the RSP may still be drawing it */
#define SLOT_WAIT 3

#define SEEN_MAX 256
#define CAP_LIGHTS_MAX 8

extern s32 gMarioCapEnabled, gMarioCapR, gMarioCapG, gMarioCapB;   /* mario_colors.c */
extern s32 gMarioShadow[];   /* percent, [0] = cap */

struct PetDef {
    u8 *packedStart, *packedEnd, *geoStart, *geoEnd;
    u8 seg, geoSeg;
    const void *geo;
    const void *anims;                /* segmented animation table, or NULL */
    u8 idle, walk, slide;
};

/* where the cap sits: in the space of the joint found by `by`, placed, turned
   and scaled. Ukiki brings its own cap (anim state), so it has none here. */
/* strapped to the back: {height, how far behind, upright}. Upright = hung on the
   whole model (y up, z forward); else on the body's first part, which follows
   the animation but only for bodies whose axes are upright too. */
static const s16 sCapBack[PET_COUNT][3] = {   /* in PracticePet order */
    {  60,  52, 0 },   /* penguin: its belly slide turns the body */
    { 110,  65, 0 },   /* Ukiki */
    { 110,  60, 1 },   /* MIPS */
    { 115,  80, 0 },   /* Boo: upper back, above the tail */
    { 115,  52, 1 },   /* mole */
    {  45,  45, 1 },   /* bat */
    { 300,  30, 1 },   /* owl */
};

enum CapJoint { JOINT_NONE, JOINT_AT, JOINT_SCALE };
static const struct CapFit {
    u8 by;
    Vec3s joint;                  /* JOINT_AT: the animated part's translation */
    Vec3s pos, rot;               /* rot in degrees */
    f32 scale;
} sCapFit[PET_COUNT] = {   /* in PracticePet order */
    { JOINT_AT,               { 0, 111, -19 }, { 0, 90, 0 },  { 0, 0, 0 },     0.9f },   /* PET_PENGUIN */
    { JOINT_NONE,             { 0, 0, 0 },     { 0, 0, 0 },   { 0, 0, 0 },     0.0f },   /* PET_UKIKI */
    { JOINT_AT,               { 64, 0, 0 },    { 120, 0, 0 }, { -90, -90, 0 }, 0.8f },   /* PET_MIPS */
    { JOINT_SCALE,            { 0, 0, 0 },     { 0, 100, 0 }, { 0, 0, 0 },     1.0f },   /* PET_BOO */
    { JOINT_AT,               { 116, 0, 0 },   { 100, 0, 0 }, { -90, -90, 0 }, 1.0f },   /* PET_MOLE */
    { JOINT_SCALE,            { 0, 0, 0 },     { 0, 140, -5 }, { 0, 0, 0 },    0.8f },   /* PET_BAT */
    { JOINT_AT,               { 96, 0, 0 },    { 100, 0, 0 }, { -90, -90, 0 }, 1.0f },   /* PET_OWL */
};

static struct PetSlot {
    s32 pet;                      /* loaded pet + 1, 0 = empty */
    s32 wait;
    struct GraphNode *node;
    struct GraphNode *cap, *capBack;   /* hidden unless worn there */
    struct Animation *anim[3];    /* by enum PetMove */
    /* copied cap lights, so they can follow Mario's cap colour */
    struct { u8 *col; u8 shade; } capLight[CAP_LIGHTS_MAX];
    s32 capLightCount;
    u32 capColor;
    u32 *capLogo;                 /* the copied cap's texture command */
} sSlots[2];

/* the slot being loaded */
static struct PetSlot *sSlot;
static u8 *sNext, *sEnd;
static u8 sSeg, sFailed;
static const struct CapFit *sFit;
static struct GraphNode *sHead, *sRoot, *sScale;
static s32 sPet;

/* what has been copied already for the model being loaded */
static struct { u32 src, size; u8 *dst; } sSeen[SEEN_MAX];
static s32 sSeenCount;

static void *pool_alloc(u32 size) {
    u8 *p = sNext;

    size = (size + 7) & ~7;
    if (p + size > sEnd) {
        sFailed = TRUE;
        return NULL;
    }
    sNext = p + size;
    return p;
}

static s32 wanted(u32 addr) {
    u32 seg = addr >> 24;

    return seg == sSeg || seg == 3;          /* 3: the cap */
}

static u8 *source(u32 addr) {
    if ((addr >> 24) == sSeg) {
        return TMP_DATA + (addr & 0x00FFFFFF);
    }
    return segmented_to_virtual((void *) addr);
}

static u32 physical(const void *p) {
    return (u32) p & 0x1FFFFFFF;
}

static u8 *find_copy(u32 addr, u32 size) {
    s32 i;

    for (i = 0; i < sSeenCount; i++) {
        if (sSeen[i].src == addr && sSeen[i].size >= size) {
            return sSeen[i].dst;
        }
    }
    return NULL;
}

static void remember(u32 addr, u32 size, u8 *dst) {
    if (sSeenCount < SEEN_MAX) {
        sSeen[sSeenCount].src = addr;
        sSeen[sSeenCount].size = size;
        sSeen[sSeenCount].dst = dst;
        sSeenCount++;
    }
}

/* copy a block of vertices, texels or lights; returns its physical address */
static u32 copy_data(u32 addr, u32 size) {
    u8 *dst;

    if (!wanted(addr)) return addr;
    dst = find_copy(addr, size);
    if (dst == NULL) {
        dst = pool_alloc(size);
        if (dst == NULL) return addr;
        bcopy(source(addr), dst, size);
        remember(addr, size, dst);
    }
    return physical(dst);
}

/* bytes the next load command reads from the image set by cmd */
static u32 texture_size(const Gfx *cmd) {
    u32 siz = (cmd->words.w0 >> 19) & 3;
    u32 width = (cmd->words.w0 & 0xFFF) + 1;
    s32 i;

    for (i = 1; i < 8; i++) {
        u32 w1 = cmd[i].words.w1;
        u8 op = cmd[i].words.w0 >> 24;

        if (op == (u8) G_LOADBLOCK) {
            return ((((w1 >> 12) & 0xFFF) + 1) << siz) >> 1;
        }
        if (op == (u8) G_LOADTILE) {
            return ((width * (((w1 & 0xFFF) >> 2) + 1)) << siz) >> 1;
        }
        if (op == (u8) G_LOADTLUT) {
            return (((w1 >> 14) & 0x3FF) + 1) * 2;
        }
    }
    return 4096;
}

static void note_cap_light(u32 src, u32 dstPhys) {
    u8 *col = (u8 *) (dstPhys | 0x80000000);

    /* the cap's red parts: pure red at some brightness */
    if ((src >> 24) == 3 && col[0] != 0 && col[1] == 0 && col[2] == 0
        && sSlot->capLightCount < CAP_LIGHTS_MAX) {
        sSlot->capLight[sSlot->capLightCount].col = col;
        sSlot->capLight[sSlot->capLightCount].shade = col[0];
        sSlot->capLightCount++;
    }
}

static u32 copy_dl(u32 addr) {
    const Gfx *src;
    Gfx *dst;
    u32 count, i;
    u8 *seen;

    if (!wanted(addr)) return addr;
    seen = find_copy(addr, 1);
    if (seen != NULL) return physical(seen);

    src = (const Gfx *) source(addr);
    for (count = 1; count < 1024; count++) {
        u32 w0 = src[count - 1].words.w0;
        u8 op = w0 >> 24;

        if (op == (u8) G_ENDDL || (op == (u8) G_DL && ((w0 >> 16) & 0xFF) != G_DL_PUSH)) break;
    }
    dst = pool_alloc(count * sizeof(Gfx));
    if (dst == NULL) return addr;
    remember(addr, 1, (u8 *) dst);

    for (i = 0; i < count; i++) {
        u32 w0 = src[i].words.w0;
        u32 w1 = src[i].words.w1;
        u8 op = w0 >> 24;

        if (op == (u8) G_DL) {
            w1 = copy_dl(w1);
        } else if (op == (u8) G_SETTIMG && addr == (u32) mario_cap_seg3_dl_03022F48) {
            /* the logo: Mario's (with his letter) instead of the loose cap's M */
            w1 = cap_emblem_pet_texture();
            sSlot->capLogo = &dst[i].words.w1;
        } else if (op == (u8) G_VTX) {
            w1 = copy_data(w1, w0 & 0xFFFF);
        } else if (op == (u8) G_SETTIMG) {
            w1 = copy_data(w1, texture_size(&src[i]));
        } else if (op == (u8) G_MOVEMEM) {
            u32 orig = w1;

            w1 = copy_data(w1, w0 & 0xFFFF);
            if (w1 != orig) note_cap_light(orig, w1);
        }
        dst[i].words.w0 = w0;
        dst[i].words.w1 = w1;
    }
    return physical(dst);
}

static void copy_tree(struct GraphNode *first) {
    struct GraphNode *n = first;

    if (first == NULL) return;
    do {
        if (sRoot == NULL && n->type == GRAPH_NODE_TYPE_ANIMATED_PART) sRoot = n;
        if (sScale == NULL && n->type == GRAPH_NODE_TYPE_SCALE) sScale = n;
        if (sHead == NULL) {
            struct GraphNodeAnimatedPart *part = (struct GraphNodeAnimatedPart *) n;

            if (sFit->by == JOINT_AT && n->type == GRAPH_NODE_TYPE_ANIMATED_PART
                && part->translation[0] == sFit->joint[0]
                && part->translation[1] == sFit->joint[1]
                && part->translation[2] == sFit->joint[2]) {
                sHead = n;
            } else if (sFit->by == JOINT_SCALE && n->type == GRAPH_NODE_TYPE_SCALE) {
                sHead = n;
            }
        }
        if (n->type == GRAPH_NODE_TYPE_ANIMATED_PART || n->type == GRAPH_NODE_TYPE_DISPLAY_LIST
            || n->type == GRAPH_NODE_TYPE_TRANSLATION_ROTATION
            || n->type == GRAPH_NODE_TYPE_TRANSLATION || n->type == GRAPH_NODE_TYPE_ROTATION
            || n->type == GRAPH_NODE_TYPE_SCALE) {
            /* all of these keep the display list right after the node header */
            struct GraphNodeDisplayList *node = (struct GraphNodeDisplayList *) n;

            if (node->displayList != NULL) {
                node->displayList = (void *) copy_dl((u32) node->displayList);
            }
        }
        if (n->type == GRAPH_NODE_TYPE_GENERATED_LIST) {
            struct GraphNodeGenerated *gen = (struct GraphNodeGenerated *) n;

            /* the mole carries its rock with this: there is no rock here */
            if ((void *) gen->fnNode.func == (void *) geo_update_projectile_pos_from_parent) {
                gen->fnNode.func = NULL;
            }
        }
        copy_tree(n->children);
        n = n->next;
    } while (n != first);
}

/* a cap below `joint`, placed, turned (degrees) and scaled */
static struct GraphNode *hang_cap(struct AllocOnlyPool *pool, struct GraphNode *joint,
                                  void *dl, const Vec3s at, const Vec3s turn, f32 scale) {
    struct GraphNodeTranslationRotation *place;
    struct GraphNodeScale *size;
    Vec3s pos, rot;
    s32 i;

    if (joint == NULL) return NULL;
    for (i = 0; i < 3; i++) {
        pos[i] = at[i];
        rot[i] = turn[i] * 0x10000 / 360;
    }
    place = init_graph_node_translation_rotation(pool, NULL, LAYER_OPAQUE, NULL, pos, rot);
    size = init_graph_node_scale(pool, NULL, LAYER_OPAQUE, dl, scale);
    if (place == NULL || size == NULL) return NULL;
    geo_add_child(&place->node, &size->node);
    geo_add_child(joint, &place->node);
    place->node.flags &= ~GRAPH_RENDER_ACTIVE;
    return &place->node;
}

static void add_cap(struct PetSlot *slot, struct AllocOnlyPool *pool) {
    void *dl = (void *) copy_dl((u32) mario_cap_seg3_dl_03022F48);
    Vec3s at, turn;

    slot->cap = hang_cap(pool, sHead, dl, sFit->pos, sFit->rot, sFit->scale);
    at[0] = 0;
    at[1] = sCapBack[sPet][0];
    at[2] = -sCapBack[sPet][1];
    turn[0] = -90;                    /* top of the cap facing backwards */
    turn[1] = turn[2] = 0;
    slot->capBack = hang_cap(pool, sCapBack[sPet][2] || sRoot == NULL
                             ? (sScale != NULL ? sScale : slot->node) : sRoot, dl, at, turn, 0.9f);
}

static struct Animation *copy_anim(const void *table, s32 index) {
    u32 addr = *(u32 *) source((u32) table + index * 4);
    const struct Animation *src = (const struct Animation *) source(addr);
    struct Animation *dst = pool_alloc(sizeof(struct Animation));
    const u16 *pairs = (const u16 *) source((u32) src->index);
    s32 n = (src->unusedBoneCount + 1) * 6;
    u32 values = 0;
    s32 i;

    if (dst == NULL) return NULL;
    for (i = 0; i < n; i += 2) {
        u32 end = pairs[i] + pairs[i + 1];
        if (end > values) values = end;
    }
    *dst = *src;
    dst->index = (const u16 *) copy_data((u32) src->index, n * sizeof(u16));
    dst->values = (const s16 *) copy_data((u32) src->values, values * sizeof(s16));
    return dst;
}

static void rom_read(u8 *dst, u8 *start, u8 *end) {
    static OSMesgQueue queue;
    static OSMesg msg;
    static OSIoMesg io;
    u32 size = (end - start + 15) & ~15;

    osCreateMesgQueue(&queue, &msg, 1);
    osInvalDCache(dst, size);
    osPiStartDma(&io, OS_MESG_PRI_NORMAL, OS_READ, (uintptr_t) start, dst, size, &queue);
    osRecvMesg(&queue, NULL, OS_MESG_BLOCK);
}

static void load_pet(struct PetSlot *slot, const struct PetDef *def) {
    struct AllocOnlyPool pool;
    void *oldGeo;

    rom_read(TMP_PACKED, def->packedStart, def->packedEnd);
    decompress(TMP_PACKED, TMP_DATA);
    rom_read(TMP_GEO, def->geoStart, def->geoEnd);

    sSlot = slot;
    sSeg = def->seg;
    sHead = sRoot = sScale = NULL;
    sSeenCount = 0;
    sFailed = FALSE;
    sNext = (u8 *) PET_POOL + (slot - sSlots) * PET_SLOT_SIZE;
    sEnd = sNext + PET_SLOT_SIZE;
    slot->capLightCount = 0;
    slot->capColor = (50 << 24) | 0xFF0000;
    slot->capLogo = NULL;
    slot->anim[0] = slot->anim[1] = slot->anim[2] = NULL;

    /* build the graph nodes from the geo layout, as a level script would */
    pool.totalSpace = 0x1000;
    pool.usedSpace = 0;
    pool.startPtr = pool.freePtr = pool_alloc(pool.totalSpace);
    oldGeo = get_segment_base_addr(def->geoSeg);
    set_segment_base_addr(def->geoSeg, TMP_GEO);
    slot->node = process_geo_layout(&pool, (void *) def->geo);
    set_segment_base_addr(def->geoSeg, oldGeo);

    copy_tree(slot->node);
    add_cap(slot, &pool);
    if (def->anims != NULL) {
        slot->anim[0] = copy_anim(def->anims, def->idle);
        slot->anim[1] = copy_anim(def->anims, def->walk);
        slot->anim[2] = def->slide == def->walk ? slot->anim[1] : copy_anim(def->anims, def->slide);
    }
    if (sFailed) {            /* out of room: leave this pet out */
        slot->node = NULL;
    }
    osWritebackDCacheAll();
}

static void load_into(struct PetSlot *slot, s32 pet) {
#define ROM(group) _##group##_mio0SegmentRomStart, _##group##_mio0SegmentRomEnd, \
                   _##group##_geoSegmentRomStart, _##group##_geoSegmentRomEnd
    const struct PetDef defs[PET_COUNT] = {
        { ROM(group7),  0x05, 0x0C, penguin_geo, penguin_seg5_anims_05008B74,
          PENGUIN_ANIM_IDLE, PENGUIN_ANIM_WALK, 1 },
        { ROM(group6),  0x05, 0x0C, ukiki_geo, ukiki_seg5_anims_05015784,
          UKIKI_ANIM_ITCH, UKIKI_ANIM_RUN, UKIKI_ANIM_RUN },
        { ROM(group15), 0x06, 0x0D, mips_geo, mips_seg6_anims_06015634, 0, 1, 1 },
        { ROM(group9),  0x05, 0x0C, boo_geo, NULL, 0, 0, 0 },
        { ROM(group6),  0x05, 0x0C, monty_mole_geo, monty_mole_seg5_anims_05007248, 3, 3, 3 },
        { ROM(group17), 0x06, 0x0D, swoop_geo, swoop_seg6_anims_060070D0, 0, 0, 0 },
        { ROM(group1),  0x05, 0x0C, hoot_geo, hoot_seg5_anims_05005768, 0, 0, 0 },
    };
#undef ROM

    sFit = &sCapFit[pet];
    sPet = pet;
    load_pet(slot, &defs[pet]);
}

/* loading borrows the ghost's memory: not during a race or replay, nor while the
   RSP may still be drawing the puppet from it */
static s32 sGhostWait;

static void update_slot(struct PetSlot *slot, s32 pet) {
    if (slot->pet == pet + 1) return;
    if (slot->pet != 0) {              /* let go first, overwrite later */
        slot->pet = 0;
        slot->wait = SLOT_WAIT;
    }
    if (slot->wait > 0) {
        slot->wait--;
        return;
    }
    if (pet < 0 || sGhostWait > 0) return;
    ghost_render_forget_tint_copy();
    load_into(slot, pet);
    slot->pet = pet + 1;
}

static void update_cap_color(struct PetSlot *slot) {
    u32 r = 255, g = 0, b = 0, light = 50, color;
    s32 i, k;

    if (gMarioCapEnabled) {
        r = gMarioCapR & 0xFF;
        g = gMarioCapG & 0xFF;
        b = gMarioCapB & 0xFF;
        light = 100 - gMarioShadow[0];
    }
    color = (light << 24) | (r << 16) | (g << 8) | b;
    if (slot->pet == 0 || color == slot->capColor) return;
    slot->capColor = color;

    for (i = 0; i < slot->capLightCount; i++) {
        u8 *col = slot->capLight[i].col;
        u32 shade = slot->capLight[i].shade;

        if (shade != 255) shade = 255 * light / 100;   /* the ambient half */

        /* a light is colour, pad, copy of the colour */
        for (k = 0; k <= 4; k += 4) {
            col[k + 0] = r * shade / 255;
            col[k + 1] = g * shade / 255;
            col[k + 2] = b * shade / 255;
        }
        osWritebackDCache(col, 8);
    }
}

static void show(struct GraphNode *node, s32 visible) {
    if (node == NULL) return;
    if (visible) {
        node->flags |= GRAPH_RENDER_ACTIVE;
    } else {
        node->flags &= ~GRAPH_RENDER_ACTIVE;
    }
}

static void show_cap(struct PetSlot *slot, s32 cap) {
    if (slot->pet == 0 || slot->node == NULL) return;
    show(slot->cap, cap == PET_CAP_HEAD);
    show(slot->capBack, cap == PET_CAP_BACK);
}

void practice_pets_update(s32 handPet, s32 followPet, s32 cap) {
    if (ghost_race_active() || ghost_replay_active()) {
        sGhostWait = SLOT_WAIT;
    } else if (sGhostWait > 0) {
        sGhostWait--;
    }
    update_slot(&sSlots[0], handPet);
    update_slot(&sSlots[1], followPet);
    show_cap(&sSlots[0], cap);
    show_cap(&sSlots[1], cap);
    update_cap_color(&sSlots[0]);
    update_cap_color(&sSlots[1]);
    {
        s32 i;

        for (i = 0; i < 2; i++) {
            u32 *logo = sSlots[i].capLogo;

            if (sSlots[i].pet != 0 && logo != NULL) {
                u32 want = cap_emblem_pet_texture();

                if (*logo != want) {
                    *logo = want;
                    osWritebackDCache(logo, 4);
                }
            }
        }
    }
}

static struct PetSlot *slot_of(s32 pet) {
    if (sSlots[0].pet == pet + 1) return &sSlots[0];
    if (sSlots[1].pet == pet + 1) return &sSlots[1];
    return NULL;
}

struct GraphNode *practice_pet_node(s32 pet) {
    struct PetSlot *slot = slot_of(pet);

    return slot != NULL ? slot->node : NULL;
}

void practice_pet_animate(struct GraphNodeObject *gfx, s32 pet, s32 move) {
    struct PetSlot *slot = slot_of(pet);
    struct Animation *anim = slot != NULL ? slot->anim[move] : NULL;

    if (gfx->animInfo.curAnim != anim) {
        gfx->animInfo.curAnim = anim;
        if (anim != NULL) {
            gfx->animInfo.animFrame =
                anim->startFrame + ((anim->flags & ANIM_FLAG_BACKWARD) ? 1 : -1);
            gfx->animInfo.animAccel = 0;
            gfx->animInfo.animYTrans = 0;
        }
    }
}

#endif /* PRACTICE_ROM */
