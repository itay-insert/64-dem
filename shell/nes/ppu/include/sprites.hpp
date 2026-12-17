#pragma once


#include "uint_definitions.h"


typedef struct {
    u8 y_position;
    u8 tile_index;
    u8 attributes;
    u8 x_position;
} __attribute__((packed)) sprite_data_t;