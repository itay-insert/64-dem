#include "uint_definitions.h"
#include "sprites.hpp"
#include 

extern u8 ppu_memory[0x4000];

u8 ppu_frame[61440] = {0};



void render_sprite
