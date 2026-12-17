#include "uint_definitions.h"
#include "ppu.hpp"
#include "palletes.hpp"

u8 ppu_memory[0x4000] = {0};



ppu_config_t config = {0};


static inline u64 ppu_calc_tick(u64 &start) {
    start = timer_read();
    return (read_freq() / 4);
}



void ppu_execute_tick(void) {
    ppu_registers_t *regs = (ppu_registers_t *)(&memory[PPU_START]);

    fetch_ppuconfig(regs, config);

    
}