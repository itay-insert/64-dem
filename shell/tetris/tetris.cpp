#include "tetris.hpp"


#define Black 0
#define Blue 1
#define Green 2
#define Cyan 3
#define Red 4
#define Purple 5
#define Brown 6
#define LightGray 7
#define DarkGray 8
#define LightBlue 9
#define LightGreen 10
#define LightCyan 11
#define LightRed 12
#define Pink 13
#define Yellow 14
#define White 15



u32 vga16_color[16] = {
    0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 
    0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
    0x555555, 0x5555ff, 0x55ff55, 0x55ffff,
    0xff5555, 0xff55ff, 0xffff55, 0xffffff
};


extern "C" int main() {
    u32 *fb = (u32 *)malloc(320*200*4);

    memset(fb, 0, 320*200*4);
    set_fb(320, 200, fb); // set up tetris 320x200 framebuffer

    for (int j = 0; j < 200; j++) {
        for (int i = 0; i < 160; i++) {
            fb[(j * 320)+i] = vga16_color[Blue];
            fb[(j * 320)+i] = vga16_color[Red];
        }
    }

    while (1) {
        u8 scancode = read_key(false, false);

        if (scancode == 0x01) {
            restore_stdout();
            return 0;
        }

        u64 frame_ticks = read_freq() / 60;
        u64 next_frame = timer_read() + frame_ticks;
        while (timer_read() < next_frame)
            __asm__ volatile("pause");
        
        sys_present();
    }
}