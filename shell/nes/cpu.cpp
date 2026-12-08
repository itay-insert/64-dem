#include "cpu.hpp"



ALU *alu = nullptr;
RegisterUnit *regs = nullptr;


u16 pc = 0;
extern u8 pflags;
extern u8 sp;


// absolute: index = 0
// indexed: index > 0
// indirect: index = 0 (1 << 1)
// indexed_indirect: (1 << 1) !index_mode index > 0
// indirect_indexed: (1 << 1) index_mode index > 0

// xy: (1 << 0): // 0 == x, 1 == y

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

const u8 Pattern0_bases[] = {
    0x21, 0x61, 0xC1, 0x41, 0xA1, 0x01, 0xE1
};

const u8 Pattern0_lens[] = {
    2, 2, 2, 3, 3, 3, 2, 2
};

const u8 Pattern0_Time[] = {
    2, 3, 4, 4, 4, 4, 6, 5
};


const u8 Pattern0_indexes[] = {
    8, 4, 0x14, 0xC, 0x1C, 0x18, 0, 0x10
};


#define END_PATTERN0 0x1C 
#define PATTERN0_LEN 8
#define PATTERN0_BASE_LEN 7

#define PATTERN0 0


const u8 Pattern1_bases[] = {
    0x06, 0x46, 0x26, 0x66
};

const u8 Pattern1_indexes[] = {
    4, 0, 0x10, 8, 0x18
};

const u8 Pattern1_lens[] = {
    1, 2, 2, 3, 3
};


const u8 Pattern1_Time[] = {
    2, 5, 6, 6, 7
};

#define END_PATTERN1 0x18
#define PATTERN1_LEN 5
#define PATTERN1_BASE_LEN 4

#define PATTERN1 1


const u8 Pattern2_bases[] = {
    0xA0, 0xA4, 0xB4, 0xAC, 0xBC
};

const u8 Pattern2_Time[] = {
    2, 3, 4, 4, 4
};

const u8 Pattern2_lens[] = {
    2, 2, 2, 3, 3
};


#define PATTERN2_LEN 5
#define PATTERN2_ADD 2

#define PATTERN2 2


const u8 Pattern3_bases[] = {
    0xC0, 0xC4, 0xCC
}; 

const u8 Pattern3_lens[] = {
    2, 2, 3
};

const u8 Pattern3_Time[] = {
    2, 3, 4
};


#define PATTERN3_LEN 3
#define PATTERN3_ADD 0x10

#define PATTERN3 3


const u8 Pattern4_bases[] = {
    0x84, 0x94, 0x8C
};


const u8 Pattern4_lens[] = {
    2, 2, 3
};


const u8 Pattern4_Time[] = {
    3, 4, 4
};


#define PATTERN4_LEN 3
#define PATTERN4_ADD 2

#define PATTERN4 4


const u8 Pattern5_bases[] = {
    0xC6, 0xD6, 0xCE, 0xDE
};

const u8 Pattern5_lens[] = {
    2, 2, 3, 3
};

const u8 Pattern5_time[] = {
    5, 6, 6, 7
};


#define PATTERN5_LEN 4
#define PATTERN5_ADD 0x20

#define PATTERN5 5

u8 dispatch_pattern(u8 *ptr) {
    u8 base = *ptr;
    for (u8 i = 0; i < PATTERN0_BASE_LEN; i++) {
        for (u8 j = 0; j < PATTERN0_LEN; j++) {
            if (base == (Pattern0_bases[i] + Pattern0_indexes[j]))
                return PATTERN0;
        }
    } // ADC, SBC, LDA, XOR, ORA, CMP, AND


    for (u8 i = 0; i < PATTERN1_BASE_LEN; i++) {
        for (u8 j = 0; j < PATTERN1_LEN; j++) {
            if (base == (Pattern1_bases[i] + Pattern1_indexes[j]))
                return PATTERN1;
        }
    } // ASL, LSR, ROL, ROR


    for (u8 i = 0; i < PATTERN2_LEN; i++) {
        if (base == Pattern2_bases[i])
            return PATTERN2;
        else if (base == (Pattern2_bases[i] + PATTERN2_ADD))
            return PATTERN2;
    } // LDX, LDY


    for (u8 i = 0; i < PATTERN3_LEN; i++) {
        if (base == Pattern3_bases[i] || base == (Pattern3_bases[i] + PATTERN3_ADD))
            return PATTERN3;
        else if (base == Pattern4_bases[i] || base == (Pattern4_bases[i] + PATTERN4_ADD))
            return PATTERN4;

    } // CPY, CPX, STX, STY


    for (u8 i = 0; i < PATTERN5_LEN; i++) {
        if (base == Pattern5_bases[i] || base == (Pattern5_bases[i] + PATTERN5_ADD))
            return PATTERN5;
    } // INC, DEC
}


