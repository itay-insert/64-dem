#include "tetris.hpp"
#include "pieces.hpp"


int width = 10; // tetris grid width
int hidth = 20; // tetris grid height


int sizeY = 0; // block vres
int sizeX = 0; // block hres

extern u32 *framebuffer;
extern int padding;

static inline void draw_block(u8 color, int row, int coulmn) {
    if (color > 15)
        return;

    int y = row * sizeY;
    int x = (row * sizeX) + padding;

    // calculate x and y starting positions from row and coulmn using sizeY and sizeX
    for (int i = y; i < (y+sizeY); i++) {
        for (int j = x; j < (x+sizeX); j++) {
            framebuffer[i * 320 + j] = vga16_color[color];
        }
    }

}


void draw_tetromino(tetromino_descriptor *tetromino, int row, int coulmn) {
    u8 color = tetromino->color;
    u8 *map = tetromino->map;
    // save tetromino map and color

    for (u8 i = 0; i < 8; i++) {
        if (map[i]) 
            draw_block(color, row + (i >> 2), coulmn + (i & 0x03));
    }
}

