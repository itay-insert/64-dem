#include "uint_definitions.h"
#include "stdio.h"
#include "unroll.hpp"
#include <bit>

extern u64 Pattern_Base;
extern u8 current_ppuctrl;

#define BEHIND_BACK (1 << 5)
#define FLIP_HOR (1 << 6)
#define FLIP_VER (1 << 7)


#define CTRL4 (1 << 4) // ppu control bit 4, background tiles
#define CTRL3 (1 << 3) // ppu control bit 3, regular tiles
#define TILE0 (1 << 0) // tile index bit 0, 8x16 tiles


void *get_tile_pointer_from_index(u8 tile_index, bool background, bool eight_by_sixteen) {
    u64 offset;
    if (!background && !eight_by_sixteen) 
        offset = (current_ppuctrl & CTRL3) ? 0x1000 : 0;
    else if (background && !eight_by_sixteen) 
        offset = (current_ppuctrl & CTRL4) ? 0x1000 : 0;
    else if (eight_by_sixteen)
        offset = (tile_index & TILE0) ? 0x1000 : 0;
        
    
    return ((void *)(Pattern_Base+offset + (tile_index<<4)));
} // get pointer from tile-index


static inline void fetch_word(u8 *dest, u8 planer0, u8 planer1, bool LSB) {
    u8 mask = 0x80;

    auto fetcher = [](std::size_t i, u8 *destin, u8 &plane0, u8 &plane1, u8 &mask, bool LS) {

        if (!LS) {
            int shift = (int)std::countr_zero((unsigned int)mask);
            destin[i] = ((plane0 & mask) >> shift) | (shift_absolute_byte(plane1 & mask, shift-1));
            mask >>= 1;
        } else if (LS) {
            destin[i] = (plane0 & 1) | ((plane1 & 1) << 1);
            plane0 >>= 1;
            plane1 >>= 1;
        }

    };

    static_for<8>([&](auto i) {
        fetcher(i, dest, planer0, planer1, mask, LSB);
    });
}



static inline void fetch_line(u8 *dest, u8 first_byte, u8 second_byte, bool flipped) {
    fetch_word(dest, first_byte, second_byte, flipped);
}




static inline void fetch_lines(u8 *src, u8 *dest, bool flip_ver, bool flip_hor, bool eight_by_sixteen) {
    int top = 8;

    u8 line[8];
    int value = flip_ver ? -1 : 1; // if flip_ver set value to -1, else set it to 1
    int start = flip_ver ? (top-1) : 0; // if flip_ver set value to 7, else set it to 0
    int target = flip_ver ? -1 : top; // if flip_ver set value to -1, else set it to 8
    // value, start and target setup


    u8 *first_ptr = src;
    u8 *second_ptr = nullptr;

    if (eight_by_sixteen && !flip_ver) 
        second_ptr = src + 16;
    else if (eight_by_sixteen && flip_ver) {
        first_ptr = src + 16;
        second_ptr = src;
    }
   
    
    
    for (int i = start; i != target; i += value) {
        u8 first_byte = first_ptr[i];
        u8 second_byte = first_ptr[i+8];

        fetch_line(line, first_byte, second_byte, flip_hor);
        memcpy((const void *)dest, (const void *)line, 8);
        dest += 8;
    }



    if (eight_by_sixteen) {
        for (int i = start; i != target; i += value) {
            u8 first_byte = second_ptr[i];
            u8 second_byte = second_ptr[i+8];

            fetch_line(line, first_byte, second_byte, flip_hor);
            memcpy((const void *)dest, (const void *)line, 8);
            dest += 8;
        }
    }

} 


static inline u8 fetch_color(u8 byte, u8 *Pallette) {
    if (byte == 0 || byte > 3)
        return 0xFF; // transperacy color

    return Pallette[byte]; // the 8-bit color value at the color index
}


static inline void fetch_colors(u8 *Array, u8 *Pallette, bool eight_by_sixteen) {
    u8 count = eight_by_sixteen ? 128 : 64;
    // if eight_by_sixteen, size of tile memory is 128, else 64

    for (u8 i = 0; i < count; i++) 
        Array[i] = fetch_color(Array[i], Pallette);

}


void fetch_tile_lines(u8 *tile_ptr, u8 *Array, u8 *Pallette, u8 attributes, bool eight_by_sixteen) {
    bool flip_hor = attributes & FLIP_HOR; // get flip_hor from attributes & bit 6
    bool flip_ver = attributes & FLIP_VER; // get flip_ver from attributes & bit 7

    fetch_lines(tile_ptr, Array, flip_ver, flip_hor, eight_by_sixteen); // decode the tile and fetch all the 64/128 color indexes 
    fetch_colors(Array, Pallette, eight_by_sixteen); // use the *Pallette to convert
    // the 64/128 color indexes to ppu color indcies
}