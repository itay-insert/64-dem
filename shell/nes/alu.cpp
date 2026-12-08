#include "alu.hpp"


ALU::ALU() {
    a = nullptr;
    b = nullptr;
}

void ALU::incdec_unit(u8 op) {
    if (!a)
        return;

    if (op == 0)
        *a++;
    else if (op == 1) 
        *a--;
}
// increment/decrement unit

void ALU::BitwiseUnit(u8 op) {
    if (!a || !b)
        return;
        // null check
    switch (op) {
        case 0: {
            *a &= *b; // and
            break;
        }

        case 1: {
            *a |= *b; // or
            break;
        }

        case 2: {
            *a ^= *b; // xor
            break;
        }

        default: {
            break;
        }
    }
}


void ALU::AddSubUnit(u8 op) {
    if (!a || !b)
        return;

    u16 expanded;
    bool c;

   if (op == 0) {
        expanded = (u16)*a + (u16)*b;
        c = expanded & ~0xFF;
        *a = (u8)(expanded & 0xFF) + (u8)c;
   } else if (op == 1) {
        expanded = (u16)*a - (u16)*b;
        c = expanded & ~0xFF;
        *a = (u8)(expanded & 0xFF) - (u8)(1-(u8)c);
   }
}


void ALU::ShiftingUnit(u8 op) {
    if (!a || !b)
        return;

    switch (op) {
        case 0: { // shift left
            *a = *a << *b;
            break;
        }

        case 1: {
            *a = *a >> *b; // shift right
            break;
        }

        case 2: {
            u8 old_c = pflags & 1;
            bool set = *a & 0x80; // and with 0x80 will give you the most signficant bit
            *a = *a << 1;
            *a |= old_c;
            pflags |= (u8)set; // rol
            break;
        }


        case 3: {
            u8 old_c = pflags & 1;
            u8 set = *a & 1;
            *a = *a >> 1;
            *a |= (old_c << 7); // ror
            pflags |= set;
            break;
        }
    }
}


#define INCDEC 0x0
#define ADDSUB 0x1
#define BITWISE 0x2
#define SHIFTING 0x3
#define CMP 0x4


void ALU::ALU_op(u8 op) {
    switch (op>>4) {
        case INCDEC: {
            incdec_unit(op&0xF);
            break;
        }


        case ADDSUB: {
            AddSubUnit(op&0xF);
            break;
        }


        case BITWISE: {
            BitwiseUnit(op&0xF);
            break;
        }

        case SHIFTING: {
            ShiftingUnit(op&0xF);
            break;
        }

        case CMP: {
            if (*a == *b) {
                pflags |= 0x2;
                pflags &= ~0x1;
            } else if (*a > *b) {
                pflags &= ~0x2;
                pflags &= ~0x1;
            } else if (*a < *b) {
                pflags &= ~0x2;
                pflags |= 0x01;
            }

            break;
        }
    } 
}