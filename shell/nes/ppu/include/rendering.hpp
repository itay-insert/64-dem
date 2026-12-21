#pragma once


#include "uint_definitions.h"
#include "sprites.hpp"


extern u8 ppu_frame[61440];
extern void reset_buffers(void);
extern void render_sprite(sprite_data_t sprite);
extern void render_background(u16 Nametable);
extern void make_frame(void);
