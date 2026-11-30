#pragma once

#include "pieces.hpp"

extern int width;
extern int hidth;

extern int sizeY;
extern int sizeX;

extern void draw_tetromino(tetromino_descriptor *tetromino, int row, int coulmn, u8 flip);

typedef struct {
    bool on;
    int row;
    int coulmn;
} block_descriptor;