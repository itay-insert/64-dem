#pragma once


#include "uint_definitions.h"
#include <stddef.h>


extern u8 pflags;

class ALU {
    u8 *a;
    u8 *b;
    void ShiftingUnit(u8 op);
    void AddSubUnit(u8 op);
    void BitwiseUnit(u8 op);
    void incdec_unit(u8 op);
    void ALU_op(u8 op);
    ALU();
};

#define INC 0
#define DEC 1
#define ADC 0x10
#define SBC 0x11
#define AND 0x20
#define OR 0x21
#define XOR 0x22
#define ASL 0x30
#define RSR 0x31
#define ROL 0x32
#define ROR 0x33
#define CMP 0x40