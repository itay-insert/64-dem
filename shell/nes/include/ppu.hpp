#pragma once


#include "uint_definitions.h"
#include "stdio.h"
#include <stdbool.h>
#include "mem.hpp"


#define W_LATCH 0x80
#define FINISH 0x40

extern u16 ppu_address;
extern u32 framebuffer[61440]; // a 61kb framebuffer

#define OAM_DMA 0x4014

#define PPU_START 0x2000
#define PPU_DISPLAY_COLORS 0x3F00

#define NAMETABLE_SIZE 0x400

#define NAMETABLE0 0x2000
#define NAMETABLE1 0x2400
#define NAMETABLE2 0x2800
#define NAMETABLE3 0x2C00

#define CTRL 0
#define MASK 1
#define STATUS 2
#define OAM_ADDR 3
#define OAM_DATA 4
#define SCROLL 5
#define PPU_ADDR 6
#define PPU_DATA 7


typedef struct {
    u8 PPUCTRL; // ppu control register
    u8 PPUMASK; // ppu mask register
    u8 PPUSTATUS; // ppu status register
    u8 OAMADDR; // sprite ram address
    u8 OAMDATA; // sprite ram data
    u8 PPUSCROLL; // ppu scroll register
    u8 PPUADDR; // ppu address register (put in ppu address in which to write ppu data)
    u8 PPUDATA; // ppu data register (store the data you wanna write)
} __attribute__((packed)) ppu_registers_t;
 // ppu registers


typedef struct {
    u8 pallete0[4];
    u8 pallete1[4];
    u8 pallete2[4];
    u8 pallete3[4];
} __attribute__((packed)) ppu_palletes_t;
 // ppu palletes


typedef struct {
    ppu_palletes_t background;
    ppu_palletes_t sprites;
} __attribute__((packed)) display_palletes_t;
// displat palletes



typedef struct {
    u16 NametableBase;
    u8 VRAMadd;
    u16 SpritePattern;
    u16 BackgroundPattern;
    bool eight_by_sixteen;
    bool output;
    bool vblank_nmi_enable;
} __attribute__((packed)) ppu_ctrl_layout_t;
// ppu control layout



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
// ppu mask layout


typedef struct {
    u8 ppu_identifier;
    bool sprite_overflow;
    bool sprite_hit0;
    bool vblank_flag;
} __attribute__((packed)) ppu_status_layout_t;


typedef struct {
    u16 x_scroll;
    u16 y_scroll;
} __attribute__((packed)) ppu_scroll_t;


typedef struct {
    ppu_ctrl_layout_t control;
    ppu_mask_layout_t mask;
    ppu_status_layout_t status;
    u16 OAM_address;
    u8 OAM_data;
    ppu_scroll_t scroll;
    u16 ppu_addr;
    u8 ppu_data;
    u8 reg_written;
} __attribute__((packed)) ppu_config_t;


static inline void fetch_ppuctrl(u8 ppuctrl, ppu_ctrl_layout_t &layout, u8 &reg_written) {
    if (!watchers_written(PPU_START+CTRL))
        return;

    watchers_set_write_status(PPU_START+CTRL, false);
    reg_written = 1;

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
    layout.SpritePattern = (select_upper & !eight_by_sixteen) ? 0x1000 : 0x0000;
    layout.BackgroundPattern = BcSelect_upper ? 0x1000 : 0x0000;

    layout.eight_by_sixteen = eight_by_sixteen;
    layout.output = ext_output;
    layout.vblank_nmi_enable = vblank_enable;
    return;
}



static inline void fetch_ppumask(u8 ppumask, ppu_mask_layout_t &layout, u8 &reg_written) {

    if (!watchers_written(PPU_START+MASK))
        return;

    watchers_set_write_status(PPU_START+MASK, false);
    reg_written = 2;

    // extract the relevant ppumask bits
    layout.greyscale = ppumask & 1;
    // ppumask bit 0

    layout.show_background_leftmost = ppumask & 2;
    // ppumask bit 1
    
    
    layout.show_sprites_leftmost = ppumask & 4;
    // ppumask bit 2


    layout.enable_background_rendering = ppumask & 0x8;
    // ppumask bit 3

    layout.enable_sprite_rendering = ppumask & 0x10;
    // ppumask bit 4


    layout.emphaize_red_nstc_green_pal = ppumask & 0x20;
    // ppumask bit 5


    layout.emphaize_green_nstc_red_pal = ppumask & 0x40;
    // ppumask bit 6


    layout.emphaize_blue = ppumask & 0x80;
    // ppumask bit 7

    return;
}



static inline ppu_status_layout_t fetch_ppustatus(u8 ppu_status, ppu_status_layout_t &layout, u8 &reg_written) {
    if (!watchers_written(PPU_START+STATUS))
        return layout;

    watchers_set_write_status(PPU_START+STATUS, false);
    reg_written = 3;

    // extract relevant ppu bits
    layout.ppu_identifier = ppu_status & 0x1F;
    // extract ppu identifier from bits 0-4

    layout.sprite_overflow = ppu_status & 0x20;
    // extract bool sprite_overflow from bit 5


    layout.sprite_hit0 = ppu_status & 0x40;
    // bit 6


    layout.vblank_flag = ppu_status & 0x80;
    // bit 7

    return layout;
}


static inline void fetch_ppu_addr(u16 *addr, u8 val, u8 &reg_written) {
    if (!watchers_written(PPU_START+PPU_ADDR))
        return;

    watchers_set_write_status(PPU_START+PPU_ADDR, false);
    reg_written = 6;

    if (ppu_address & W_LATCH) {
        *addr = (ppu_address & 0x3F00) | val;
        ppu_address |= FINISH;
    } else if (!(ppu_address & W_LATCH)) {
        *addr = ((u16)val << 8);
        ppu_address |= W_LATCH;
    }
}


static inline void fetch_scroll(ppu_scroll_t &scroll, u8 ppuscroll, u8 ctrl, u8 &reg_written) {
    if (!watchers_written(PPU_START+SCROLL)) 
        return;

    watchers_set_write_status(PPU_START+SCROLL, false);

    reg_written = 7;

    if (ppu_address & W_LATCH) 
        scroll.x_scroll = (u16)(((u16)(ctrl & 1) << 8) | ppuscroll); 
    else 
        scroll.y_scroll = (u16)(((u16)(ctrl & 3) << 8) | ppuscroll);

}


static inline void fetch_ppuconfig(ppu_registers_t *regs, ppu_config_t &config) {

    fetch_ppuctrl(regs->PPUCTRL, config.control, config.reg_written);
    fetch_ppumask(regs->PPUMASK, config.mask, config.reg_written);
    fetch_ppustatus(regs->PPUSTATUS, config.status, config.reg_written);
    
    if (watchers_written(OAM_DMA)) {
        config.OAM_address = ((u16)read_mem(OAM_DMA) << 16) | (u16)regs->OAMDATA;
        watchers_set_write_status(OAM_DMA, false);
        config.reg_written = 5;
    }

    if (watchers_written(PPU_START+OAM_DATA)) {
        config.OAM_data = regs->OAMDATA;
        watchers_set_write_status(PPU_START+OAM_DATA, false);
        config.reg_written = 6;
    }

    fetch_ppu_addr(&config.ppu_addr, regs->PPUADDR, config.reg_written);
    fetch_scroll(config.scroll, regs->PPUSCROLL, regs->PPUCTRL, config.reg_written);
}