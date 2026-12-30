#ifndef PRACTICE_PETS_H
#define PRACTICE_PETS_H

#include "types.h"

/* The pet models, loaded from the player's own ROM into Expansion RAM so they
   exist in every level. Only the ones in use are loaded: one in the hand, one
   following. */

enum PracticePet { PET_PENGUIN, PET_UKIKI, PET_MIPS, PET_BOO, PET_MOLE, PET_BAT, PET_OWL, PET_COUNT };

/* what a pet is doing, picks its animation */
enum PetMove { PET_STAND, PET_WALK, PET_SLIDE };

enum PetCap { PET_CAP_OFF, PET_CAP_HEAD, PET_CAP_BACK };

/* once per frame: the pet wanted in the hand and the one following, -1 = none */
void practice_pets_update(s32 handPet, s32 followPet, s32 cap);   /* cap: enum PetCap */
struct GraphNode *practice_pet_node(s32 pet);     /* NULL while it is not loaded */
void practice_pet_animate(struct GraphNodeObject *gfx, s32 pet, s32 move);

#endif
