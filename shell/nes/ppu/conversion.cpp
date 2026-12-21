#include "fb.hpp" // provides the framebuffer to conversion.cpp
#include "palletes.hpp" // provides the ppu pallete


extern u8 ppu_frame[FB_SIZE];


void render_frame(void) {
    for (int i = 0; i < FB_SIZE; i++) { 
        u8 color_index = ppu_frame[i];
        framebuffer[i] = ppu_pallete[color_index];
    }
}

