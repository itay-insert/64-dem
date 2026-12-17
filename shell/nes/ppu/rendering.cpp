#include "uint_definitions.h"
#include "sprites.hpp"


extern u8 ppu_memory[0x4000];
extern u8 *pallettes;

u8 ppu_frame[61440] = {0};



void render_sprite(sprite_data_t sprite) {
    // TODO: 
}

static inline void draw_half(u8 pallette, u8 *Nametable, u8 x, u8 y) {
    sprite_data_t sprite;
    u8 index = 16 + (pallette << 2);
    for (u8 i = 0; i < 4; i++) {
        u16 Nametable_index = (((y + ((i>>1) << 3)) << 8) + (x + ((i & 1) << 3))) % 240;
        sprite.pallete = &pallettes[index];
        sprite.attributes = 0;
        sprite.tile_index = Nametable[Nametable_index];
        sprite.x_position = x + ((i & 1) << 3);
        sprite.y_position = y + ((i>>1) << 3);
        sprite.eight_by_sixteen = false;
        render_sprite(sprite);
    }
}


void render_region(u8 attributes, u8 *Nametable, u8 x_base, u8 y_base) {
    sprite_data_t sprite;
    for (u8 i = 0; i < 4; i++) {
        u8 pallette = attributes & 2;
        draw_half(pallette, Nametable, x_base+((i & 1) << 4), y_base+((i>>1) << 4));
        attributes = attributes >> 2;
    }
}


void render_background(u16 Nametable) {
    u8 *attributes = (u8 *)(&ppu_memory[Nametable]);
    
    for (u8 i = 0; i < 8; i++) {
        
    }
}
