#include "uint_definitions.h"
#include "sys.h"
#include "stdio.h"
#include "pieces.hpp"
#include "graphics.hpp"
#include "fonts.hpp"

extern block_descriptor blocks[8];

class TetrominoObject {
    private:
        int directions[4];
        u8 dir_flag;

        void outside(void);
        void MoveBlocks(int x_amt, int y_amt, int *current_row, int *current_coulmn);
        void move_blocks(void);


    public:
        int row;
        int coulmn;

        int former_row;
        int former_coulmn;
        
        u8 flip;
        tetromino_descriptor *type;
        block_descriptor ObjBlocks[8];
        block_descriptor former_blocks[8];
        void AdjustPositions(void);
        bool CanChange(int xamt, int yamt);
        void DrawObj(void);
};


TetrominoObject Obj{};
TetrominoObject *object = nullptr;


bool grid[200] = {0};
u8 grid_colors[200] = {0};


static inline void set_grid(int coulmn, int row, bool val) {
    if ((row * 10 + coulmn) > 199)
        return;

    grid[row * 10 + coulmn] = val;
}

static inline void set_grid_color(int coulmn, int row, u8 color) {
    if ((row * 10 + coulmn) > 199)
        return;

    grid_colors[row * 10 + coulmn] = color;
}

static inline bool check_collision(int coulmn, int row) {
    if (row == 19)
        return true;

    if (grid[(row+1) * 10 + coulmn])
        return true;
    else 
        return false;
}

bool lost = false;
bool row_cleared = false;

int rows_cleared = 0;


static inline bool scan_row(int row) {
    int count = 0;
    // scan all 10 coulmns
    for (int i = 0; i < 10; i++) {
        if (grid[row * 10 + i])
            count++;
    }

    if (count == 10)
        return true;
    else 
        return false;
}


static inline void ClearRow(int row) {
    for (int i = 0; i < 10; i++) {
        grid[row * 10 + i] = false;
    }
}


static inline int CopyRow(int dest, int src) {
    if (src > 19 || src < 0)
        return 1;

    if (dest > 19 || dest < 0)
        return 1;


    for (int i = 0; i < 10; i++) {
        int src_index = src * 10 + i;
        int dest_index = dest * 10 + i;
        grid[dest_index] = grid[src_index]; // copy the grid object to the destination position
        grid_colors[dest_index] = grid_colors[src_index]; // copy the grid colors as well
    }

    return 0;
}


static inline void MoveRowDown(int row) {
    if (row > 19 || row < 0)
        return; // invalid row

    if (CopyRow(row+1, row))
        return; // return if failed to copy row

    ClearRow(row);
}


static void check_rows(void) {
    int row = 0;
    int coulmn = 0;
    for (int i = coulmn; i < (coulmn+10); i++) {
        if (grid[row * 10 + i]) {
            lost = true;
            return;
        }
    }

    // scan all 20 rows
    for (int i = row; i < 20; i++) {
        if (i > 0 && scan_row(i)) {
            row_cleared = true;
            beep(550, 500);
            for (int j = (i-1); j >= 0; j--) 
                MoveRowDown(j);
            
        }
    }

}



#define UP_DIR 0
#define DOWN_DIR 1
#define LEFT_DIR 2
#define RIGHT_DIR 3


#define UP_MASK (1 << 0)
#define DOWN_MASK (1 << 1)
#define LEFT_MASK (1 << 2)
#define RIGHT_MASK (1 << 3)

static inline bool inside(int row, int coulmn) {
    if (row < 0 || row > 19)
        return false;

    if (coulmn < 0 || coulmn > 9)
        return false;


    return grid[row * 10 + coulmn];
}



static inline void push_block(block_descriptor *block, u8 amt, bool left) {
   
    if (left)
        block->coulmn -= amt;
    else
        block->coulmn += amt;


}


void TetrominoObject::outside(void) {
    dir_flag = 0;

    for (u8 i = 0; i < 8; i++) {
        if (ObjBlocks[i].on) {

            int x = ObjBlocks[i].coulmn;
            int y = ObjBlocks[i].row;


            if (x < 0) {
                int distance = -x; // neg the neg
                directions[RIGHT_DIR] = distance;
                dir_flag |= (1 << RIGHT_DIR);
            } else if (x > 9) {
                int distance = x - 9;
                directions[LEFT_DIR] = distance;
                dir_flag |= (1 << LEFT_DIR);
            } 


            if (inside(ObjBlocks[i].row, ObjBlocks[i].coulmn) && !inside(former_blocks[i].row, former_blocks[i].coulmn)) {
                if (former_blocks[i].coulmn < ObjBlocks[i].coulmn) {
                    int distance = ObjBlocks[i].coulmn - former_blocks[i].coulmn;
                    directions[LEFT_DIR] = distance;
                    dir_flag |= (1 << LEFT_DIR);
                } else if (former_blocks[i].coulmn > ObjBlocks[i].coulmn) {
                    int distance  = former_blocks[i].coulmn - ObjBlocks[i].coulmn;
                    directions[RIGHT_DIR] = distance;
                    dir_flag |= (1 << RIGHT_DIR);
                }


                if (former_blocks[i].row < ObjBlocks[i].row) {
                    int distance = ObjBlocks[i].row - former_blocks[i].row;
                    directions[UP_DIR] = distance;
                    dir_flag |= (1 << UP_DIR);
                } else if (ObjBlocks[i].row < former_blocks[i].row) {
                    int distance = former_blocks[i].row - ObjBlocks[i].row;
                    directions[DOWN_DIR] = distance;
                    dir_flag |= (1 << DOWN_DIR);
                }
            } 


            if (y < 0) {
                int distance = -y; // neg the neg
                directions[DOWN_DIR] = distance;
                dir_flag |= (1 << DOWN_DIR);
            } else if (y > 19) {
                int distance = y - 19;
                directions[UP_DIR] = distance;
                dir_flag |= (1 << UP_DIR);
            }

        }

    }
}


void TetrominoObject::MoveBlocks(int x_amt, int y_amt, int *current_row, int *current_coulmn) {
    *current_coulmn += x_amt;
    *current_row += y_amt;

    for (u8 i = 0; i < 8; i++) {
        if (ObjBlocks[i].on) {
            ObjBlocks[i].coulmn += x_amt;
            ObjBlocks[i].row += y_amt;
        }
    }
}


void TetrominoObject::move_blocks(void) {
    if (dir_flag & RIGHT_MASK) 
        MoveBlocks(directions[RIGHT_DIR], 0, &row, &coulmn);
    else if (dir_flag & LEFT_MASK)
        MoveBlocks(-directions[LEFT_DIR], 0, &row, &coulmn);
    
    if (dir_flag & UP_MASK)
        MoveBlocks(0, -directions[UP_DIR], &row, &coulmn);
    else if (dir_flag & DOWN_MASK)
        MoveBlocks(0, directions[DOWN_DIR], &row, &coulmn);
}


void TetrominoObject::AdjustPositions(void) {
    if (type->ch == 'O')
        flip %= 1;
    else if (type->ch == 'I' || type->ch == 'S' || type->ch == 'Z') 
        flip %= 2;
    else if (type->ch == 'J' || type->ch == 'L' || type->ch == 'T')
        flip %= 4;


    u8 color = type->color;
    u8 *map = type->map;
    // save tetromino map and color

    for (u8 i = 0; i < 8; i++) {
        ObjBlocks[i].on = (bool)map[i];
        ObjBlocks[i].row = row + (i >> 2);
        ObjBlocks[i].coulmn = coulmn + (i & 0x03);
        transform_90(&ObjBlocks[i].coulmn, &ObjBlocks[i].row, coulmn, row, flip);
    }

  
    do {
        outside(); // first call
        if (dir_flag) 
            move_blocks();
    } while (dir_flag);
}



void TetrominoObject::DrawObj(void) {
    // adjust flip count according to tetromino count


    for (u8 i = 0; i < 8; i++) {
        if (ObjBlocks[i].on)
            draw_block(type->color, ObjBlocks[i].row, ObjBlocks[i].coulmn);
    }
       
    for (u8 i = 0; i < 8; i++) {
        if (ObjBlocks[i].on) {
            if (check_collision(ObjBlocks[i].coulmn, ObjBlocks[i].row)) {
                if (ObjBlocks[i].timeout) {
                    for (u8 j = 0; j < 8; j++) {
                        if (ObjBlocks[j].on) {
                            ObjBlocks[i].timeout = false;
                            set_grid(ObjBlocks[j].coulmn, ObjBlocks[j].row, true);
                            set_grid_color(ObjBlocks[j].coulmn, ObjBlocks[j].row, type->color);
                        }
                    }

                    object = nullptr;
                    type->statistics++;
                    check_rows();
                    break;
                } else {
                    ObjBlocks[i].timeout = true;
                }
            }
        }
    }
 
}


// calcalute a random number from current year, month, day, hour, minute, second, tick
static inline int random(void) {
    rtc_data rt = get_dateAndTime(); // get date and time in the rtc descriptor
    u64 current_tick = timer_read();
    // read current tick

    u64 n = ((u64)rt.year * (u64)rt.month * (u64)rt.day * (u64)rt.hour) * ((u64)rt.min * (u64)rt.sec * current_tick);
    int random = ((int)((u32)n % 7)); 
    return random;
}


#define UP 0x48
#define LEFT 0x4B
#define RIGHT 0x4D
#define DOWN 0x50


bool inside_loop = false;
u8 row_count = 0;
int score = 0;
int level = 0;
int ran = 0xFFFFFFFF;

int Game(int *fps, u8 scancode) {
    if (object == nullptr) {
        if (ran == 0xFFFFFFFF)
            ran = random();

        Obj.coulmn = 3;
        Obj.row = 0;
        Obj.former_coulmn = 3;
        Obj.former_row = 0;
        Obj.type = &tetrominos[ran];
        Obj.flip = 0;
        u8 *map = Obj.type->map;
        // save tetromino map and color

        block_descriptor *ObjBlocks = Obj.former_blocks;

        for (u8 i = 0; i < 8; i++) {
            ObjBlocks[i].on = (bool)map[i];
            ObjBlocks[i].row = Obj.former_row + (i >> 2);
            ObjBlocks[i].coulmn = Obj.former_coulmn + (i & 0x03);
            ObjBlocks[i].timeout = false;
            Obj.ObjBlocks[i] = ObjBlocks[i];
        }


        object = &Obj;

        ran = random();
    }

   
    switch (scancode) {
        case 0x01: {
            stop_playback();
            return 1;
        }

        case UP: {
            if (object->flip == 4)
                object->flip = 0;
            else 
                object->flip++;
            break;
        }

        case DOWN: {
            object->row++;
            break;
        }

        case RIGHT: {
            object->coulmn++;
            break;
        }

        case LEFT: {
            object->coulmn--;
            break;
        }


        case 29: { // ctrl
            object->row += 20;
            break;
        }

        case 0x38: { // alt
            beep(550, 500);

            do {
                scancode = read_key(false, false);
            } while (scancode != 0xB8);

            u32 volume = get_volume();
            set_volume(0);

            do {
                scancode = read_key(false, false);
                if (scancode == 1) {
                    set_volume(volume);
                    stop_playback();
                    return 1;
                }

            } while (scancode != 0x38);

            do {
                scancode = read_key(false, false);
            } while (scancode != 0xB8);
            
            beep(550, 500);
            set_volume(volume);
        }


        default: {
            break;
        }
    }

    object->AdjustPositions();

    if (!inside_loop) {
        object->row++;
        inside_loop = true;
    }
   

    object->AdjustPositions();
    object->DrawObj();


    if (object != nullptr) {
        object->former_row = object->row;
        object->former_coulmn = object->coulmn;
        for (u8 i = 0; i < 8; i++) {
            object->former_blocks[i] = object->ObjBlocks[i];
        }
    }


    for (int i = 0; i < 20; i++) {
        for (int j = 0; j < 10; j++) {
            if (grid[i * 10 + j]) {
                u8 color = grid_colors[i*10+j];
                draw_block(color, i, j);
            }
        }
    }

    set_global_color(1);
    for (int i = 0; i < framebuffer_height / font_height; i++) {
        draw_char('*', 24, i);
        draw_char('*', 38, i);
    }

    set_global_color(15);
    println("TETRIS.ELF", 0, 0); // file name
    println("Alexey pajnto @1984", 1, 0);  // credits
    println("Nintendo @1988", 2, 0);
    println("OS ABI: 64-dem", 3, 0);
    println("Port by: Itay Madem", 4, 0);


    char *str = "STATISTICS:"; // statistics
    println(str, 5, 0);

    println("I ", 6, 1);
    print_unsigned((u32)tetrominos[0].statistics, 6, 3);

    println("J ", 6, 5);
    print_unsigned((u32)tetrominos[1].statistics, 6, 7);

    println("L ", 6, 9);
    print_unsigned((u32)tetrominos[2].statistics, 6, 11);

    println("O ", 6, 13);
    print_unsigned((u32)tetrominos[3].statistics, 6, 15);

    println("S ", 6, 17);
    print_unsigned((u32)tetrominos[4].statistics, 6, 19);

    println("T ", 7, 1);
    print_unsigned((u32)tetrominos[5].statistics, 7, 3);

    println("Z ", 7, 5);
    print_unsigned((u32)tetrominos[6].statistics, 7, 7);


    char *str0 = "ROWS CLEARED:"; // print rows cleared and score
    println(str0, 8, 2);
    print_unsigned((u32)rows_cleared, 9, 2+get_size(str0)-3);
    
    char *str1 = "SCORE:";
    println(str1, 10, 2);
    print_unsigned((u32)score, 11, 2+get_size(str1)-3);


    char *str2 = "LEVEL:";
    println(str2, 12, 2);
    print_unsigned((u32)level, 13, 2+get_size(str2)-3);

    println("?: Down down Up flip", 14, 0); // controls
    println("LEFT left RIGHT right", 15, 0);
    println("CTRL drop ALT pause", 16, 0);
    println("Next:", 17, 3); // draw next tetromino
    draw_tetromino(&tetrominos[ran], 17, 2);
    

    if (row_cleared) {
        row_cleared = false;
        rows_cleared++;
        score += 200;
        row_count++;
        if (row_count == 10) {
            ++(*fps);
            level++;
            row_count = 0;
        }
    } else if (lost)
        return 1;


    return 0;
}
