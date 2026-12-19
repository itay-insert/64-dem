#pragma once


#include "uint_definitions.h"


typedef struct {
    u8 y_position;
    u8 tile_index;
    u8 attributes;
    u8 x_position;
    u8 *pallete;
    bool eight_by_sixteen;
    bool behind_background;
} __attribute__((packed)) sprite_data_t;