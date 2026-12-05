#include "tetris.hpp"
#include "pieces.hpp"
#include "graphics.hpp"
#include "collision.hpp"


int rows = 0;
int coulmns = 0;

u32 *framebuffer = nullptr;

int padding = 200;

int fps = 2; 

static inline u64 calc_frames(int fps) {
    u64 frames = read_freq() / (fps / 2);
    if (fps % 2)
        frames -= read_freq() / ((fps % 2) << 2);
    return frames;
}


#define UP 0x48
#define LEFT 0x4B
#define RIGHT 0x4D
#define DOWN 0x50

extern bool inside_loop;


extern "C" int main() {
    Get(&rows, &coulmns, getshellsize());
    cursor_Setpos(0, rows-1);

    sizeX = 100 / width;
    sizeY = framebuffer_height / hidth;



    constexpr int width = framebuffer_width;
    constexpr int height = framebuffer_height;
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

    
    char *file = "TETRIS.WAV";
    int fd = fs_open(file, RD_ONLY, 0);
    if (fd < 0) {
        printf("tetris.elf: cannot open %s\n", file);
        return 1;
    }

    struct fs_stat st;

    if (fs_stat(file, &st) != 0) {
        printf("tetris.elf: cannot get stat for file %s\n", file);
        return 1;
    }

    void *pcm = malloc(st.size);
    fs_read(fd, pcm, st.size);
    stop_playback();
    play_pcm(pcm);

    while (1) {

        if (stop_poll()) {
            stop_playback();
            play_pcm(pcm);
        }


        u8 scancode = 0;

        inside_loop = false;
        u64 frameticks = calc_frames(fps);
        u64 current_tick = timer_read();
        u64 mask = get_max_ticks();

        while (((timer_read() - current_tick) & mask) < frameticks) {
            scancode = read_key(false, false);
            if (scancode == UP || scancode == DOWN || scancode == RIGHT || scancode == LEFT || scancode == 0x01 || scancode == 0x38 || scancode == 29) {
                inside_loop = true;
                memset(fb, 0, width * height * sizeof(*fb));
                int res = Game(&fps, scancode);
                if (res)
                    goto exit;
                sys_present();
                inside_loop = false;
            }
            __asm__ volatile("pause");
        }

        memset(fb, 0, width * height * sizeof(*fb));
        int res = Game(&fps, 0);
        if (res)
            goto exit;
            

        sys_present(); // present the user framebuffer

       
    }

    exit:
        stop_playback();
        restore_stdout();
        clear_screen();
        cursor_Setpos(0, 0);
        free(fb);
        set_timeout();
        return 0;
}
