#include "uint_definitions.h"
#include "sys.h"
#include "stdio.h"
#include "pieces.hpp"
#include "graphics.hpp"

extern block_descriptor blocks[8];

class TetrominoObject {
    int row;
    int coulmn;
    u8 flip;
    tetromino_descriptor *type;
    block_descriptor ObjBlocks[8];
    void DrawObj(void);
};

bool grid[200] = {0};

static inline void set_grid(int coulmn, int row) {
    grid[row * 20 + coulmn]
}

void TetrominoObject::DrawObj(void) {
    // adjust flip count according to tetromino count

    if (type->ch == 'O')
        flip &= 1;
    else if (type->ch == 'I' || type->ch == 'S' || type->ch == 'Z') 
        flip &= 2;
    else if (type->ch == 'J' || type->ch == 'L' || type->ch == 'T')
        flip &= 4;


    draw_tetromino(type, &row, &coulmn, flip);

    for (u8 i = 0; i < 8; i++)
        ObjBlocks[i] = blocks[i]; // save transformed block positions

    
}

TetrominoObject Obj = {0};
TetrominoObject *object = nullptr;


// calcalute a random number from current year, month, day, hour, minute, second, tick
static inline int random(void) {
    rtc_data rt = get_dateAndTime(); // get date and time in the rtc descriptor
    u64 current_tick = timer_read();
    // read current tick

    u64 n = ((u64)rt.year * (u64)rt.month * (u64)rt.day * (u64)rt.hour) / ((u64)rt.min * (u64)rt.sec * current_tick);
    int random = ((int)n % 7); 
}

int Game(u8 *fps, u8 scancode) {
    if (object == nullptr) {
        int ran = random();
        Obj.coulmn = 3;
        Obj.row = 0;
        Obj.type = &tetrominos[ran];
        object = &Obj;
    }


}