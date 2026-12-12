#pragma once


#include "uint_definitions.h"
#include "sys.h"
#include "stdio.h"
#include "hlp.hpp"

#define PHA 0xC
#define PLA 0xD
#define PHP 0xE
#define PLP 0xF

extern u8 memory[0x10000];
extern u8 accumulator;

extern u8 sp;
extern u8 pflags;

class RegisterUnit {
    u8 x;
    u8 y;
    RegisterUnit();
    void reg_op(u32 ins);
    void reg_incdec(u8 op);
};

void stack_transfers(u8 opcode);