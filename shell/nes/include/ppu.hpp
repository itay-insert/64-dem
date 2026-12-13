#pragma once


#include "uint_definitions.h"
#include <stdbool.h>

extern u8 memory[0x10000];
extern u32 framebuffer[61440]; // a 61kb framebuffer

#define PPU_START 0x2000
#define PPU_DISPLAY_COLORS 0x3F00

#define NAMETABLE_SIZE 0x400

#define NAMETABLE0 0x2000
#define NAMETABLE1 0x2400
#define NAMETABLE2 0x2800
#define NAMETABLE3 0x2C00


typedef struct {
    u8 PPUCTRL;
    u8 PPUMASK;
    u8 PPUSTATUS;
    u8 OAMADDR;
    u8 OAMDATA;
    u8 PPUSCROLL;
    u8 PPUADDR;
    u8 PPUDATA;
} __attribute__((packed)) ppu_registers_t;


typedef struct {
    u8 pallete0[4];
    u8 pallete1[4];
    u8 pallete2[4];
    u8 pallete3[4];
} __attribute__((packed)) ppu_palletes_t;


typedef struct {
    ppu_palletes_t background;
    ppu_palletes_t sprites;
} __attribute__((packed)) display_palletes_t;


typedef struct {
    u16 NametableBase;
    u8 VRAMadd;
    u16 SpritePattern;
    u16 BackgroundPattern;
    bool eight_by_sixteen;
    bool output;
    bool vblank_enable;
} __attribute__((packed)) ppu_ctrl_layout_t;


typedef struct {
    bool greyscale;
    bool show_background_leftmost;
    bool show_sprites_leftmost;
    bool enable_background_rendering;
    bool enable_sprite_rendering;
    bool emphaize_red_nstc_green_pal;
    bool emphaize_green_nstc_red_pal;
    bool emphaize_blue;
} __attribute__((packed)) ppu_mask_layout_t;



static inline ppu_ctrl_layout_t fetch_ppuctrl(ppu_registers_t *regs) {
    ppu_ctrl_layout_t layout = {0};
    u8 ppuctrl = regs->PPUCTRL;

    // extract relevant bits

    u8 nametable_selec = ppuctrl & 0x3;
    // extract the nametable select bits (bits 0 - 1) using an AND with 3
   
    bool add_32 = ppuctrl & 0x4;
    // extract bool add_32 from ppuctrl bit 2 using an AND with 4

    bool select_upper = ppuctrl & 0x8;
    // extract bool select_upper from ppuctrl bit 3 using an AND with 8


    bool BcSelect_upper = ppuctrl & 0x10;
    // extract BcSelect_upper from ppuctrl bit 4 using an AND with 0x10


    bool eight_by_sixteen = ppuctrl & 0x20;
    // extract bool eight_by_sixteen from ppuctrl bit 5 using an AND with 0x20

    bool ext_output = ppuctrl & 0x40;
    // extract bool ext_output from ppuctrl bit 6 using an AND with 0x40

    bool vblank_enable = ppuctrl & 0x80;
    // extract bool vblank_enable from ppuctrl bit 7 using an AND with 0x80

    switch (nametable_selec) {
        case 0: {
            layout.NametableBase = NAMETABLE0;
            break;
        }


        case 1: {
            layout.NametableBase = NAMETABLE1;
            break;
        }


        case 2: {
            layout.NametableBase = NAMETABLE2;
            break;
        }


        case 3: {
            layout.NametableBase = NAMETABLE3;
            break;
        }

        default: {
            break;
        }
    } // extract the nametable base address from the nametable select bits

    layout.VRAMadd = add_32 ? 32 : 1;
    layout.SpritePattern = (select_upper & !eight_by_sixteen) 0x1000 : 0x0000;
    layout.BackgroundPattern = BcSelect_upper ? 0x1000 : 0x0000;

    layout.eight_by_sixteen = eight_by_sixteen;
    layout.output = ext_output;
    layout.vblank_enable = vblank_enable;
    return layout;
}