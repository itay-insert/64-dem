#pragma once


#include "uint_definitions.h"
#include "sys.h"
#include "stdio.h"
#include "hlp.hpp"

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