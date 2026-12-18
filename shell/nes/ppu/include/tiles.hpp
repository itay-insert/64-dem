#pragma once


#include "uint_definitions.h"
#include "sprites.hpp"

void *get_tile_pointer_from_index(u8 tile_index);
void fetch_tile_line(u64 *Pointer_to_tile_ptr, u8 *Array, u8 *Pallette, u8 attributes);