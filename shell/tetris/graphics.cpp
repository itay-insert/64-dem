#include "tetris.hpp"
#include "graphics.hpp"
#include "fonts.hpp"


int width = 10; // tetris grid width
int hidth = 20; // tetris grid height


int sizeY = 0; // block vres
int sizeX = 0; // block hres

extern u32 *framebuffer;
extern int padding;

void draw_block(u8 color, int row, int coulmn) {
    if (color > 15)
        return;

    int y = row * sizeY;
    int x = (coulmn * sizeX) + padding;

    // calculate x and y starting positions from row and coulmn using sizeY and sizeX
    for (int i = y; i < (y+sizeY); i++) {
        for (int j = x; j < (x+sizeX); j++) {
            framebuffer[i * framebuffer_width + j] = vga16_color[color];
        }
    }


}


block_descriptor Blocks[8] = {0};

void draw_tetromino(tetromino_descriptor *tetromino, int row, int coulmn) {
    u8 color = tetromino->color;
    u8 *map = tetromino->map;



    for (u8 i = 0; i < 8; i++) {
        Blocks[i].on = (bool)map[i];
        Blocks[i].row = row + (i >> 2);
        Blocks[i].coulmn = coulmn + (i & 0x03);
        if (Blocks[i].on) {
            int x = Blocks[i].coulmn * 10;
            int y = Blocks[i].row * 10;
            for (int i = y; i < (y+sizeY); i++) {
                for (int j = x; j < (x+sizeX); j++) {
                    framebuffer[i * 320 + j] = vga16_color[color];
                }
            }
        }
    }
}




void transform_90(int *x, int *y, int x_base, int y_base, u8 flip) {
    for (u8 i = 0; i < flip; i++) {
        int dx = *x;
        int dy = *y;
        *x = x_base + (dy - y_base);
        *y = y_base - (dx - x_base);
    }

}

u8 global_textcolor = White;
u8 background_color = Black;


void draw_16color(int x, int y, u8 color) {
    if (color > 15)
        return;

    framebuffer[y * framebuffer_width + x] = vga16_color[color];
}


void draw_char(char ch, int column, int row) {
    if ((unsigned)column >= framebuffer_width / font_width ||
        (unsigned)row >= framebuffer_height / font_height)
        return;

    const int x = column * font_width;
    const int y = row * font_height;
    const auto *glyph = font_data + (u8)ch * font_height;
    for (int i = 0; i < font_height; ++i) {
        for (int j = 0; j < font_width; ++j) {
            const bool foreground = glyph[i] & (0x80u >> j);
            draw_16color(x + j, y + i, foreground ? global_textcolor : background_color);
        }
    }
}



void print_unsigned(unsigned int x, int row, int coulmn) {
    char buffer[10];   // enough for a 32-bit unsigned int
    int i = 0;

    do {
        buffer[i++] = '0' + (x % 10);
        x /= 10;
    } while (x != 0);

    while (i > 0) {
        draw_char(buffer[--i], coulmn, row);
        coulmn++;
	}

}




void println(char *str, int row, int coulmn) {
    while (*str != '\0') {
        if (*str == '\n') {
            row++;
            str++;
        } else {
            draw_char(*str, coulmn, row);
            coulmn++;
            str++;
        }
    }
}


void set_global_color(u8 color) {
    global_textcolor = color;
}
