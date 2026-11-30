#include "tetris.hpp"
#include "pieces.hpp"


u32 vga16_color[16] = {
    0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 
    0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
    0x555555, 0x5555ff, 0x55ff55, 0x55ffff,
    0xff5555, 0xff55ff, 0xffff55, 0xffffff
}; // vga 16-color pallette


tetromino_descriptor tetrominos[7] = {
    {
        {0, 0, 0, 0, 1, 1, 1, 1}, // I piece
        Cyan,
        'I'
    },


    {
        {0, 1, 0, 0, 0, 1, 1, 1}, // J piece
        Blue,
        'J'
    },


    {
        {0, 0, 0, 1, 0, 1, 1, 1}, // L piece
        Brown,
        'L'
    },


    {
        {0, 1, 1, 0, 0, 1, 1, 0}, // O piece
        Yellow,
        'O'
    },


    {
        {0, 1, 1, 0, 1, 1, 0, 0}, // S piece
        Green,
        'S'
    },


    {
        {0, 1, 0, 0, 1, 1, 1, 0}, // T piece
        Purple,
        'T'
    },


    {
        {1, 1, 0, 0, 0, 1, 1, 0}, // Z piece
        Red,
        'Z'
    },

}; // tetris tetrominos