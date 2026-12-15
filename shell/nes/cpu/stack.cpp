#include "uint_definitions.h"
#include "mem.hpp"


extern u16 pc;
extern u8 pflags;
u8 sp = 0xFF;


void jump_to_subroutine(u16 addr) {
    write_mem(0x100+sp, (u8)((pc+2) >> 8));
    sp--; // save high byte of return address on stack
    write_mem(0x100+sp, (u8)((pc+2) & 0xff));
    sp--; // save low byte of return address on stack
    pc = addr; // set PC to the subroutine address
}



void return_from_subroutine(void) {
    sp++;
    u16 addr = load_16(0x100+sp);
    sp++;

    pc = addr + 1; // set the return address back to the pc
}



void return_from_interrupt(void) {
    sp++;
    pflags = read_mem(0x100+sp);
    sp++;
    u16 addr = load_16(0x100+sp);
    sp++;

    pc = addr;
}




void brk(void) {
    pc += 2;
    write_mem(0x100+sp, (u8)((pc+1) >> 8));
    sp--; // save high byte of return address on stack
    write_mem(0x100+sp, (u8)((pc+1) & 0xff));
    sp--; // save low byte of return address on stack

    write_mem(0x100+sp, pflags);
    sp--;

    pflags |= 0x4;
    pc = load_16(0xFFFE);
}
