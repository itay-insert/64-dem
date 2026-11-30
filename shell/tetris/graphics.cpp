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

typedef struct {
    bool on;
    int row;
    int coulmn;
} block_descriptor;

block_descriptor blocks[8] = {0};



static inline void transform_90(int *x, int *y, int x_base, int y_base, u8 flip) {
    for (u8 i = 0; i < flip; i++) {
        int dx = *x;
        int dy = *y;
        *x = x_base + (dy - y_base);
        *y = y_base - (dx - x_base);
    }

}

#define UP 0
#define DOWN 1
#define LEFT 2
#define RIGHT 3

#define UP_MASK (1 << 0)
#define DOWN_MASK (1 << 1)
#define LEFT_MASK (1 << 2)
#define RIGHT_MASK (1 << 3)

int directions[4] = {0}; // everything 0
u8 dir_flag = 0;

static void outside(void) {
    dir_flag = 0;
    // set dir_flag to 0


    for (u8 i = 0; i < 8; i++) {
        int x = blocks[i].coulmn;
        int y = blocks[i].row;

        if (x < 0) {
            int distance = -x; // neg the neg
            directions[LEFT] = distance;
            dir_flag |= (1 << LEFT);
        } else if (x > 9) {
            int distance = x - 9;
            directions[RIGHT] = distance;
            dir_flag |= (1 << RIGHT);
        } 


        if (y < 0) {
            int distance = -y; // neg the neg
            directions[UP] = distance;
            dir_flag |= (1 << UP);
        } else if (y > 19) {
            int distance = y - 19;
            directions[DOWN] = distance;
            dir_flag |= (1 << DOWN);
        }

    }
    
}

static void MoveBlocks(int x_amt, int y_amt) {
    for (u8 i = 0; i < 8; i++) {
        blocks[i].coulmn += x_amt;
        blocks[i].row += y_amt;
    }
}

static void move_blocks(void) {
    if (dir_flag & LEFT_MASK) 
}

void draw_tetromino(tetromino_descriptor *tetromino, int row, int coulmn, u8 flip) {
    u8 color = tetromino->color;
    u8 *map = tetromino->map;
    // save tetromino map and color

    for (u8 i = 0; i < 8; i++) {
        blocks[i].on = (bool)map[i];
        blocks[i].row = row + (i >> 2);
        blocks[i].coulmn = coulmn + (i & 0x03);
        transform_90(&blocks[i].coulmn, &blocks[i].row, coulmn, row, flip);
    }

  
    do {
        outside(); // first call
        if (dir_flag) 
            move_blocks();
    } while (dir_flag);
    
  
}

