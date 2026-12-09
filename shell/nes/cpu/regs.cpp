#include "regs.hpp"


RegisterUnit::RegisterUnit() {
    x = 0;
    y = 0;
    accumulator = 0; // reset all 6502 registers
}

#define LDA 0
#define LDX 1
#define LDY 2
#define STA 3
#define STX 4
#define STY 5


#define TAX 6
#define TAY 7
#define TXA 8
#define TYA 9
#define TSX 0xA
#define TXS 0xB


#define PHA 0xC
#define PLA 0xD
#define PHP 0xE
#define PLP 0xF

static inline u8 load(bool imm, u8 val, u16 addr, u8 index, bool rel) {
    addr = rel ? (addr + index) : (addr);

    if (imm)
        return val;
    else if (!imm)
        return memory[addr];
}


static inline void store(u8 val, u16 addr, bool rel, u8 index) {
    addr = rel ? (addr + index) : addr;
    memory[addr] = val;
}


static inline u8 dispatch_xy(u8 x, u8 y, bool xy) {
    if (!xy)
        return x;
    else if (xy)
        return y;
}


static inline void dispatch_index(u8 *index, u16 *addr, u8 y, u8 x, bool index_mode) {
    bool indexed_indirect = ((*index & 2) && !index_mode);
    bool indirect_indexed = ((*index & 2) && index_mode);
    bool indexed = (!indexed_indirect && !indirect_indexed);
    bool xy = *index & 1;

    if (indexed) {
        *index = dispatch_xy(x, y, xy);
    } else if (indexed_indirect) {
        *index = dispatch_xy(x, y, xy);
        u64 address = &memory[*addr + *index];
        *index = 0;
        *addr = load_16(address);
    } else if (indirect_indexed) {
        *index = dispatch_xy(x, y, xy);
        u64 address = &memory[*addr];
        *addr = load_16(address);
    }
}




static inline void load_unit(u8 opcode, bool imm, u8 *x, u8 *y, u8 val, u16 addr, bool rel, u8 index, bool index_mode) {
    
    if (rel)
        dispatch_index(&index, &addr, *y, *x, index_mode);
   
    switch (opcode) {
        case LDA: {
            accumulator = load(imm, val, addr, index, rel);
            break;
        } // handle LDA


        case LDX: { // handle LDX
            *x = load(imm, val, addr, index, rel);
            break;
        }


        case LDY: { // handle LDY
            *y = load(imm, val, addr, index, rel);
            break;
        }

        case STA: { // handle STA
            store(accumulator, addr, rel, index);
            break;
        }

        case STX: { // handle STX
            store(*x, addr, rel, index);
            break;
        }


        case STY: { // handle STY
            store(*y, addr, rel, index);
            break;
        }

        default: {
            break;
        }
    }
}


static inline void transfer_unit(u8 opcode, u8 *x, u8 *y) {
    switch (opcode) {
        case TAX: {
            *x = accumulator;
            break;
        }

        case TAY: {
            *y = accumulator;
            break;
        }


        case TXA: {
            accumulator = *x;
            break;
        }


        case TYA: {
            accumulator = *y;
            break;
        }


        case TSX: {
            *x = sp;
            break;
        }

        case TXS: {
            sp = *x;
            break;
        }

        default: {
            break;
        }
    }
}


static inline void stack_transfers(u8 opcode) {
    switch (opcode) {
        case PHA: {
            memory[0x100+sp] = accumulator;
            sp--;
            break;
        }


        case PLA: {
            sp++;
            accumulator = memory[0x100+sp];
            break;
        }

        case PHP: {
            memory[0x100+sp] = pflags;
            sp--;
            break;
        }

        case PLP: {
            sp++;
            pflags = memory[0x100+sp];
            break;
        }

        default: {
            break;
        }
    }
}


void RegisterUnit::reg_op(u32 ins, bool index_mode) {
    u8 opcode = (ins >> 24);
    u8 imm = (ins >> 16) & 0xFF;
    u16 addr = ins & 0xFFFF;

        // dispatch ins

    if (opcode < 0x60) {
        load_unit(opcode>>4, opcode&0x1, &x, &y, imm, addr, opcode&0x2, (opcode>>2)&0x2, index_mode);
    } else if (opcode >= 0x60 && opcode < 0xC0) {
        transfer_unit(opcode>>4, &x, &y);
    } else if (opcode >= 0xC0 && opcode <= 0xF) {
        stack_transfers(opcode>>4);
    }

}



void RegisterUnit::reg_incdec(u8 op) {
    switch (op) {
        case 0: {
            x++;
            break;
        }

        case 1: {
            x--;
            break;
        }

        case 2: {
            y++;
            break;
        }


        case 3: {
            y--;
            break;
        }

        default: {
            break;
        }
    }
}

