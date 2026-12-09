#include "cpudef.hpp"

const u8 Pattern0_bases[] = {
    0x21, 0x61, 0xC1, 0x41, 0xA1, 0x01, 0xE1
};

const u8 Pattern0_addressing_modes[] = {
    IMM, PG_Z, PG_Z_X, ABSOLUTE, ABSOLUTE_X, ABSOLUTE_Y, INDIRECT_X, INDIRECT_Y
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



const u8 Pattern1_bases[] = {
    0x06, 0x46, 0x26, 0x66
};


const u8 Pattern1_addressing_modes[] = {
    AC, PG_Z, PG_Z_X, ABSOLUTE, ABSOLUTE_X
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



const u8 Pattern2_bases[] = {
    0xA0, 0xA4, 0xB4, 0xAC, 0xBC
};

const u8 Pattern2_addressing_modes[] = {
    IMM, PG_Z, PG_Z_OPPOSITE, ABSOLUTE, ABSOLUTE_OPPOSITE
};

const u8 Pattern2_Time[] = {
    2, 3, 4, 4, 4
};

const u8 Pattern2_lens[] = {
    2, 2, 2, 3, 3
};



const u8 Pattern3_bases[] = {
    0xC0, 0xC4, 0xCC
}; 

const u8 Pattern3_addressing_modes[] = {
    IMM, PG_Z, ABSOLUTE
};

const u8 Pattern3_lens[] = {
    2, 2, 3
};

const u8 Pattern3_Time[] = {
    2, 3, 4
};



const u8 Pattern4_bases[] = {
    0x84, 0x94, 0x8C
};


const u8 Pattern4_addressing_modes[] = {
    PG_Z, PG_Z_OPPOSITE, ABSOLUTE
};
 

const u8 Pattern4_lens[] = {
    2, 2, 3
};


const u8 Pattern4_Time[] = {
    3, 4, 4
};


const u8 Pattern5_bases[] = {
    0xC6, 0xD6, 0xCE, 0xDE
};


const u8 Pattern5_addresing_modes[] = {
    PG_Z, PG_Z_X, ABSOLUTE, ABSOLUTE_X
};

const u8 Pattern5_lens[] = {
    2, 2, 3, 3
};

const u8 Pattern5_time[] = {
    5, 6, 6, 7
};


const u8 execptions[] = {
    0x24, 0x2c, PATTERN_OP, 0x10, 0x20, 0x08, 0xAA, 0x8A, 0xCA, 0xE8, 0xA8, 0x98, 0x88, 0xC8,
    0x60, 0x40, 0x9A, 0xBA, 0x48, 0x68, 0x08, 0x28, 0xEA, 0x20, 0x4C, 0x6C, PATTERN_OP, 0x18, 
    0x20, 0x07, 0x00, 0xFF, 0xFF
};

const u8 execptions_cycles[] = {
    0x03, 0x04, PATTERN_OP, 0x02, 0x08, PATTERN_OP, 0x02, 0x08, 0x06, 0x06, 0x02, 0x02, 0x03
    0x04, 0x03, 0x04, 0x02, 0x06, 0x03, 0x05, PATTERN_OP, 0x02, 0x07, 0x07
};

const u8 execptions_bytes[] = {
    0x02, 0x03, PATTERN_OP, 0x01, 0x08, PATTERN_OP, 0x01, 0x08, 0x01, 0x01, PATTERN_OP, 0x01, 
    0x06, 0x01, 0x03, 0x03, 0x03, PATTERN_OP, 0x01, 0x07, 0x01
};


const u8 execptions_addressing_modes[] = {
    PG_Z, ABSOLUTE, PATTERN_OP, RELATIVE, 0x08, PATTERN_OP, IMPLIED, 0x08, PATTERN_OP, IMPLIED,
    0x09, ABSOLUTE, ABSOLUTE, INDIRECT, PATTERN_OP, IMPLIED, 0x08 
};