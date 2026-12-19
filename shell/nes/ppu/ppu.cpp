#include "uint_definitions.h"
#include "ppu.hpp"
#include "palletes.hpp"

u8 ppu_memory[0x4000] = {0};
u8 current_ppuctrl;
u64 Pattern_Base;


bool Pattern_Base_not_set = true;

ppu_config_t config = {0};


static inline u64 ppu_calc_tick(u64 &start) {
    start = timer_read();
    return (read_freq() / 4);
}



void ppu_execute_tick(void) {
    if (Pattern_Base_not_set) {
        Pattern_Base_not_set = false;
        Pattern_Base = (u64)&ppu_memory[0x0000];
    }

    ppu_registers_t *regs = (ppu_registers_t *)(&memory[PPU_START]);
    current_ppuctrl = regs->PPUCTRL;


    fetch_ppuconfig(regs, config);

    
}