#pragma once

#include "pieces.hpp"

constexpr int framebuffer_width = 320;
constexpr int framebuffer_height = 200;

extern int width;
extern int hidth;

extern int sizeY;
extern int sizeX;


extern void draw_block(u8 color, int row, int coulmn);
extern void draw_tetromino(tetromino_descriptor *tetromino, int row, int coulmn);
extern void transform_90(int *x, int *y, int x_base, int y_base, u8 flip);

extern void draw_char(char ch, int column, int row);
extern void print_unsigned(unsigned int x, int row, int coulmn);
extern void println(char *str, int row, int coulmn);
extern void set_global_color(u8 color);

typedef struct {
    bool on;
    bool timeout;
    int row;
    int coulmn;
} block_descriptor;
