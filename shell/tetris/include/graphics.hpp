#pragma once

#include "pieces.hpp"

extern int width;
extern int hidth;

extern int sizeY;
extern int sizeX;


extern void draw_block(u8 color, int row, int coulmn);
extern void transform_90(int *x, int *y, int x_base, int y_base, u8 flip);

typedef struct {
    bool on;
    bool timeout;
    int row;
    int coulmn;
} block_descriptor;