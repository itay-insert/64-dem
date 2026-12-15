#include "cpu.hpp"
#include "mem.hpp"

extern u8 imm;
extern u8 pg_z;
extern u16 addr;
extern void match_opcode(u8 Base);

ALU *alu = nullptr;
RegisterUnit *regs = nullptr;


u16 pc = 0;
extern u8 pflags;
extern u8 sp;

extern u64 timer_freq;
extern u64 cycle_duration;

u64 current_duration = 0;
u64 timer_start = 0;


typedef struct {
    u8 bytes[6];
    u8 time;
    u8 size;
    u8 addressing_mode;
} instruction_descriptor_t;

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

    pc = load_16(0xFFFC); // go to the address at the reset vector
}



pattern_descriptor_t dispatch_pattern(u8 base) {
    pattern_descriptor_t pattern = {0};

    for (u8 i = 0; i < PATTERN0_BASE_LEN; i++) {
        for (u8 j = 0; j < PATTERN0_LEN; j++) {
            if (base == (Pattern0_bases[i] + Pattern0_indexes[j])) {
                pattern.pattern_index = Pattern0;
                pattern.base_index = j;
                pattern.base = base;
                return pattern;
            }
        }
    } // ADC, SBC, LDA, XOR, ORA, CMP, AND


    for (u8 i = 0; i < PATTERN1_BASE_LEN; i++) {
        for (u8 j = 0; j < PATTERN1_LEN; j++) {
            if (base == (Pattern1_bases[i] + Pattern1_indexes[j])) {
                pattern.pattern_index = PATTERN1;
                pattern.base_index = j;
                pattern.base = base;
                return pattern;
            }
        }
    } // ASL, LSR, ROL, ROR


    for (u8 i = 0; i < PATTERN2_LEN; i++) {
        if (base == Pattern2_bases[i]) {
            pattern.pattern_index = PATTERN2;
            pattern.base_index = i;
            pattern.base = base;
            return pattern;
        } else if (base == (Pattern2_bases[i] + PATTERN2_ADD)) {
            pattern.pattern_index = PATTERN2;
            pattern.base_index = i;
            pattern.base = base;
            return pattern;
        }
    } // LDX, LDY


    for (u8 i = 0; i < PATTERN3_LEN; i++) {
        if (base == Pattern3_bases[i] || base == (Pattern3_bases[i] + PATTERN3_ADD)) {
            pattern.pattern_index = PATTERN3;
            pattern.base_index = i;
            pattern.base = base;
            return pattern;
        } else if (base == Pattern4_bases[i] || base == (Pattern4_bases[i] + PATTERN4_ADD)) {
            pattern.pattern_index = PATTERN4;
            pattern.base_index = i;
            pattern.base = base;
            return pattern;
        }

    } // CPY, CPX, STX, STY


    for (u8 i = 0; i < PATTERN5_LEN; i++) {
        if (base == Pattern5_bases[i] || base == (Pattern5_bases[i] + PATTERN5_ADD)) {
            pattern.pattern_index = PATTERN5;
            pattern.base_index = i;
            pattern.base = base;
            return pattern;
        }
            
    } // INC, DEC

    pattern.pattern_index = PATTERN_INVALID;
    pattern.base_index = 0xff;
    pattern.base = base;
    return pattern;
}


static inline void fill_ins(u8 *ptr, u8 len) {
    for (u8 i = 0; i < len; i++) {
        ptr[i] = read_mem(pc);
        pc++;
    }
}



static inline instruction_descriptor_t take_instruction(pattern_descriptor_t desc) {
    instruction_descriptor_t ins = {0};
    fetcher fetch;
    u8 len;
    u8 cycles;
    u8 base;
    u8 addressing_mode;
    fetch.fetch_pattern(desc, &cycles, &addressing_mode, &base, &len);
    fill_ins(ins.bytes, len);
    ins.size = len;
    ins.time = cycles;
    ins.addressing_mode = addressing_mode;
    return ins;
}


static inline void set_timeout(u8 cycles) {
    timer_start = timer_read();
    current_duration = cycle_duration * cycles;
}



static inline 



static inline void execute_instruction(instruction_descriptor_t ins) {
    set_timeout(ins.time);

    // execution
    
    pg_z = (ins.addressing_mode == RELATIVE || ins.addressing_mode == PG_Z
    || ins.addressing_mode == PG_Z_X || ins.addressing_mode == PG_Z_OPPOSITE) ? ins.bytes[1] : 0;
    imm = (ins.addressing_mode == IMM) ? ins.bytes[1] : 0;
    addr = (ins.addressing_mode == ABSOLUTE || ins.addressing_mode == ABSOLUTE_X ||
    ins.addressing_mode == ABSOLUTE_Y || ins.addressing_mode == ABSOLUTE_OPPOSITE) ?
        (ins.bytes[1] | ((u16)ins.bytes[2] << 8)) : 0;

    match_opcode(ins.bytes[0]); // execute instruction
    



    while (timer_read() - timer_start < current_duration)
        __asm__ volatile("pause");
}


void next_instruction(void) {
    u8 base = read_mem(pc);
    pattern_descriptor_t pattern = dispatch_pattern(base);
    instruction_descriptor_t ins = take_instruction(pattern);

}
