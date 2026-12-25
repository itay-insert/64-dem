#include "uint_definitions.h"
#include "sprites.hpp"
#include "tiles.hpp"
#include "stdio.h"
#include "fbdef.hpp"
#include "oam.hpp"
#include "mem.hpp"

// 64-dem's stdio.h provides memset(void *buff, int v, u64 size);

extern u8 ppu_memory[0x4000];
extern u8 *pallettes;


u8 ppu_frame[61440] = {0xFF};
u8 behind_the_background[61440] = {0xFF};
u8 above_the_background[61440] = {0xFF};


bool behind_set[61440] = {0};

#define TRANS 0xFF


void reset_buffers(void) {
    // instead of encoding the lengths i could've just used FB_SIZE... ugh nevermind
    memset((const void *)ppu_frame, 0xFF, 61440); // reset ppu_frame: all bytes == 0xFF 
    memset((const void *)behind_the_background, 0xFF, 61440); // reset behind_the_background: all bytes == 0xFF
    memset((const void *)above_the_background, 0xFF, 61440); // reset above_the_background: all bytes == 0xFF 
}


void render_sprite(sprite_data_t sprite) {
    u8 line[8<<3];

    int y_count = sprite.eight_by_sixteen ? 16 : 8;
    u8 *tile_ptr = (u8 *)get_tile_pointer_from_index(sprite.tile_index, true, false);
    bool background = sprite.behind_background;
    fetch_tile_lines(tile_ptr, line, sprite.pallete, sprite.attributes, sprite.eight_by_sixteen);

    for (int i = sprite.y_position; i < (sprite.y_position+y_count); i++) {

        for (int j = sprite.x_position; j < (sprite.x_position+8); j++) {
            u8 color = line[((i - sprite.y_position) << 3) + (j - sprite.x_position)];
            u8 *frame = background ? behind_the_background : above_the_background;
            if (background)
                behind_set[(i<<8)+j] = true;

            u8 former = frame[(i<<8)+j];
            frame[(i<<8)+j] = (color == TRANS) ? former : color;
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
        sprite.behind_background = false;
        render_sprite(sprite);
    }
}


static inline void render_region(u8 attributes, u8 *Nametable, u8 x_base, u8 y_base) {
    sprite_data_t sprite;
    for (int i = 0; i < 4; i++) {
        u8 pallette = attributes & 3;
        draw_half(pallette, Nametable, x_base+((i & 1) << 4), y_base+((i>>1) << 4));
        attributes = attributes >> 2;
    }
}


void render_background(u16 Nametable, u8 PPUMASK) {
    if (!(PPUMASK & (1 << 3)))
        return; // hide background


    u8 *attributes = (u8 *)(&ppu_memory[Nametable+0x3C0]);
    u8 *Nametable = (u8 *)(&ppu_memory[Nametable]);
    
    for (int i = 0; i < 64; i++) 
        render_region(attributes[i], Nametable, ((i<<5)&0xFF), ((i<<5)&~0xFF));
    
}

static inline void OAM_sprite_render(OAM_SPRITE_T oam, bool eight_by_sixteen) {
    sprite_data_t sprite = {0};
    u8 pallette = oam.attributes & 3;
    bool behind_background = oam.attributes & 5;

    sprite.pallete = &pallettes[pallette << 2];
    sprite.eight_by_sixteen = eight_by_sixteen;
    sprite.behind_background = behind_background;
    sprite.tile_index = oam.tile_index;
    sprite.x_position = oam.x_position;
    sprite.y_position = oam.y_position;
    sprite.attributes = oam.attributes;

    render_sprite(sprite);
}



// OAMADDR currently unused cause lack of time
void OAM_render(u8 PPUCTRL, u8 PPUSTATUS, u8 PPUMASK, u8 &OAMDMA, u8 &OAMDATA, bool &oam_written) {
    if (!(PPUMASK & (1 << 4)) || !oam_written)
        return; // sprite rendering disabled


    u16 address = ((u16)OAMDMA << 8) | 0;

    OAM_SPRITE_T *sprites = (OAM_SPRITE_T *)(&memory[address]);


}


void make_frame(void) {
    u8 background_color = ppu_memory[0x3F00];
    // entry 0 of the PPU pallette ram contains the background/transperacy color

    for (int i = 0; i < FB_SIZE; i++) {
        u8 current_bk = behind_the_background[i];
        u8 current_abk = above_the_background[i];

        if (behind_set[i] && (current_bk != 0xFF))
            ppu_frame[i] = behind_the_background[i];


        if (current_abk != 0xFF)
            ppu_frame[i] = current_abk;
    }
} 