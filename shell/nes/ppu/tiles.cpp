#include "uint_definitions.h"

extern u64 Pattern_Base;

#define BEHIND_BACK (1 << 5)
#define FLIP_HOR (1 << 6)
#define FLIP_VER (1 << 7)


void *get_tile_pointer_from_index(u8 tile_index) {
    return ((void *)(Pattern_Base + (tile_index<<4)));
}