#pragma once


#include "uint_definitions.h"
#include "sprites.hpp"

void *get_tile_pointer_from_index(u8 tile_index, bool background, bool eight_by_sixteen);
void fetch_tile_lines(u8 *tile_ptr, u8 *Array, u8 *Pallette, u8 attributes, bool eight_by_sixteen);