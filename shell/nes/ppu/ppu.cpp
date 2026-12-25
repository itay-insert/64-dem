#include "uint_definitions.h"
#include "palletes.hpp"


static inline void select_planes(u8 *plane0, u8 *plane1, u8 *tile_ptr, int index) {
    *plane0 = tile_ptr[index];
    *plane1 = tile_ptr[index+8];
}


static inline void decode_planes(u8 plane0, u8 plane1, u8 *ptr) {
    
}


void decode_tile(u8 *tile_ptr, u8 *Array, bool flip_ver, bool flip_hor, bool eight_by_sixteen) {
    u8 line[8];
    int limit = eight_by_sixteen ? 16 : 8;

    for (int i = 0; i < limit; i++) {
        u8 plane0, plane1;
        int index = flip_ver ? (limit-i-1) : i;

        if (eight_by_sixteen && index > 7)
            index += 8;

        select_planes(&plane0, &plane1, tile_ptr, index)

    }
}



void ppu_main() {

}
