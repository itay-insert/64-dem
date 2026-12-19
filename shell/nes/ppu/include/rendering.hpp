#pragma once


#include "uint_definitions.h"


extern u8 ppu_frame[61440];
extern void render_sprite(sprite_data_t sprite);
extern void render_background(u16 Nametable);
extern void make_frame(void);
