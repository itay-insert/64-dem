#pragma once
#include "uint_definitions.h"

typedef struct {
    u8 pattern_index;
    u8 base_index;
    u8 base;
} pattern_descriptor_t;


typedef struct {
    u8 base;
    u8 cycles;
    u8 bytes;
    u8 addressing_mode;
    bool found;
} execption_descriptor_t;

// absolute: index = 0
// indexed: index > 0
// indirect: index = 0 (1 << 1)
// indexed_indirect: (1 << 1) !index_mode index > 0
// indirect_indexed: (1 << 1) index_mode index > 0

// xy: (1 << 0): // 0 == x, 1 == y

#define IMM 0
#define PG_Z  1
#define PG_Z_X 2
#define ABSOLUTE 3
#define ABSOLUTE_X 4
#define ABSOLUTE_Y 5
#define INDIRECT_X 6
#define INDIRECT_Y 7
#define AC 8
#define PG_Z_OPPOSITE 9
#define ABSOLUTE_OPPOSITE 10
#define IMPLIED 11
#define RELATIVE 12
#define INDIRECT 13



#define END_PATTERN0 0x1C 
#define PATTERN0_LEN 8
#define PATTERN0_BASE_LEN 7

#define PATTERN0 0


#define END_PATTERN1 0x18
#define PATTERN1_LEN 5
#define PATTERN1_BASE_LEN 4

#define PATTERN1 1


#define PATTERN2_LEN 5
#define PATTERN2_ADD 2

#define PATTERN2 2


#define PATTERN3_LEN 3
#define PATTERN3_ADD 0x10

#define PATTERN3 3

#define PATTERN4_LEN 3
#define PATTERN4_ADD 2

#define PATTERN4 4


#define PATTERN5_LEN 4
#define PATTERN5_ADD 0x20

#define PATTERN5 5
#define PATTERN_INVALID 0xFF

#define PATTERN_OP 0xFF


extern const u8 Pattern0_bases[];
extern const u8 Pattern0_addressing_modes[];
extern const u8 Pattern0_lens[];
extern const u8 Pattern0_Time[];
extern const u8 Pattern0_indexes[];


extern const u8 Pattern1_bases[];
extern const u8 Pattern1_addressing_modes[];
extern const u8 Pattern1_lens[];
extern const u8 Pattern1_Time[];
extern const u8 Pattern1_indexes[];


extern const u8 Pattern2_bases[];
extern const u8 Pattern2_addressing_modes[];
extern const u8 Pattern2_lens[];
extern const u8 Pattern2_Time[];


extern const u8 Pattern3_bases[];
extern const u8 Pattern3_addressing_modes[];
extern const u8 Pattern3_lens[];
extern const u8 Pattern3_Time[];


extern const u8 Pattern4_bases[];
extern const u8 Pattern4_addressing_modes[];
extern const u8 Pattern4_lens[];
extern const u8 Pattern4_Time[];



extern const u8 Pattern5_bases[];
extern const u8 Pattern5_addressing_modes[];
extern const u8 Pattern5_lens[];
extern const u8 Pattern5_Time[];


extern const u8 execptions[];
extern const u8 execptions_cycles[];
extern const u8 execptions_bytes[];
extern const u8 execptions_addressing_modes[];