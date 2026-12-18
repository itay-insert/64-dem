#include "uint_definitions.h"
#include "sprites.hpp"
#include "tiles.hpp"


extern u8 ppu_memory[0x4000];
extern u8 *pallettes;

u8 ppu_frame[61440] = {0};

#define TRANS 0xFF

void render_sprite(sprite_data_t sprite) {
    u8 line[8];

    int y_count = sprite.eight_by_sixteen ? 16 : 8;
    u8 *tile_ptr = (u8 *)get_tile_pointer_from_index(sprite.tile_index);

    for (int i = sprite.y_position; i < (sprite.y_position+y_count); i++) {
        fetch_tile_line((u64 *)((u64)&tile_ptr), 
        line, 
        sprite.pallete, 
        sprite.attributes); // would increase tile_ptr for us

        for (int j = sprite.x_position; j < (sprite.x_position+8); j++) {
            u8 color = line[j - sprite.x_position]
            u8 former = ppu_frame[(i<<8)+j];
            ppu_frame[(i<<8)+j] = (color == TRANS) ? former : color;
        }
    }

}

static inline void draw_half(u8 pallette, u8 *Nametable, u8 x, u8 y) {
    sprite_data_t sprite;
    u8 index = 16 + (pallette << 2);
    for (int i = 0; i < 4; i++) {
        u16 Nametable_index = (((y + ((i>>1) << 3)) << 8) + (x + ((i & 1) << 3))) % 240;
        sprite.pallete = &pallettes[index];
        sprite.attributes = 0;
        sprite.tile_index = Nametable[Nametable_index];
        sprite.x_position = x + ((i & 1) << 3);
        sprite.y_position = y + ((i>>1) << 3);
        sprite.eight_by_sixteen = false;
        sprite.background = true;
        render_sprite(sprite);
    }
}


static inline void render_region(u8 attributes, u8 *Nametable, u8 x_base, u8 y_base) {
    sprite_data_t sprite;
    for (int i = 0; i < 4; i++) {
        u8 pallette = attributes & 2;
        draw_half(pallette, Nametable, x_base+((i & 1) << 4), y_base+((i>>1) << 4));
        attributes = attributes >> 2;
    }
}


void render_background(u16 Nametable) {
    u8 *attributes = (u8 *)(&ppu_memory[Nametable+0x3C0]);
    u8 *Nametable = (u8 *)(&ppu_memory[Nametable]);
    
    for (int i = 0; i < 64; i++) 
        render_region(attributes[i], Nametable, ((i<<5)&0xFF), ((i<<5)&~0xFF));
    
}
