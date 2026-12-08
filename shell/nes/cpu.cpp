#include "cpu.hpp"



ALU *alu = nullptr;
RegisterUnit *regs = nullptr;


u16 pc = 0;
extern u8 pflags;
extern u8 sp;


void Reset(void) {
    if (!alu) 
        alu = new ALU[1];

    if (!regs)
        regs = new RegisterUnit[1];

    alu->a = 0;
    alu->b = 0;

    pflags = ~(1 << 2);
    sp = 0xFF;

    regs->x = 0;
    regs->y = 0;

    pc = load_16(&memory[0xFFFC]); // go to the address at the reset vector
}



