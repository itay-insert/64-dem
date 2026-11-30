#include "tetris.hpp"
#include "pieces.hpp"
#include "graphics.hpp"
#include "collision.hpp"


int rows = 0;
int coulmns = 0;

u32 *framebuffer = nullptr;

int padding = 220;

u8 fps = 0; 

static inline u64 calc_frames(u8 fps) {
    return (read_freq() / fps);
}

extern "C" int main() {
    Get(&rows, &coulmns, getshellsize());
    cursor_Setpos(0, rows-1);

    sizeX = 100 / width;
    sizeY = 200 / hidth;



    constexpr int width = 320;
    constexpr int height = 200;
    constexpr u32 red = 0xaa0000;
    constexpr u32 blue = 0x0000aa;

    u32 *fb = static_cast<u32 *>(malloc(width * height * sizeof(u32)));
    if (!fb) {
        printf("tetris: could not allocate framebuffer\n");
        return 1;
    }

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) // fill screen with black
            fb[y * width + x] = 0;
    }

    framebuffer = fb; // expose framebuffer to graphics.cpp

    if (set_fb(width, height, fb) != 0) {
        free(fb);
        printf("tetris: could not set up framebuffer\n");
        return 1;
    }

    int row = 0;
    int coulmn = 0;

    for (u8 i = 0; i < 7; i++) 
        draw_tetromino(&tetrominos[i], row + ((i >> 1) << 1), coulmn + ((i & 1) * 6), 0);
    


    while (1) {
        u8 scancode = read_key(false, false);
        // read current scancode

        if (scancode == 0x01) { // exit game if escape pressed
            restore_stdout();
            clear_screen();
            cursor_Setpos(0, 0);
            free(fb);
            set_timeout();
            return 0;
        }

        u64 frameticks = calc_frames(fps);
        u64 nextframe = (timer_read() + frameticks) % get_max_ticks();

        while (timer_read() < nextframe) {
            Game(&fps, scancode);
        }

        sys_present(); // present the user framebuffer
    }

}
