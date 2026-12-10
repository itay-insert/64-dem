#include "alu.hpp"


#define PF_C (1 << 0)
#define PF_Z (1 << 1)
#define PF_V (1 << 6)
#define PF_N (1 << 7)
#define PF_D (1 << 3)

static inline void check(u8 a) {
    if (a & 0x80) {
        pflags |= PF_N;
    }
}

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
            check(*a);
            break;
        }

        case 1: {
            *a |= *b; // or
            check(*a);
            break;
        }

        case 2: {
            *a ^= *b; // xor
            check(*a);
            break;
        }

        default: {
            break;
        }
    }
}

static inline u8 BCD(u8 val) {
    u8 out = 0;
    u8 count = 0;
    while (val > 0) {
        u8 n = val % 16;
        if (n >= 0xA)
            n += 6;

        if (count > 0)
            out += (n * (16 << (count-1)));
        else 
            out += n;

        val /= 16;
        count++;
    }

    return out;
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
        if (pflags & PF_D) 
            *a = BCD(*a);
        check(*a);
        if (c) 
            pflags |= PF_V;
   } else if (op == 1) {
        expanded = (u16)*a - (u16)*b;
        c = expanded & ~0xFF;
        *a = (u8)(expanded & 0xFF) - (u8)(1-(u8)c);
        if (pflags & PF_D) 
            *a = BCD(*a);
        check(*a);
        if (c)
            pflags |= PF_V;
   }
}


static inline void push_bit(u8 *byte, u8 bit) {
    if (bit) 
        *byte |= bit;
    else if (!bit)
        *byte &= ~bit; 
}


void ALU::ShiftingUnit(u8 op) {
    if (!a || !b)
        return;

    switch (op) {
        case 0: { // shift left
            bool bit7 = *a & 0x80;
            push_bit(&pflags, (u8)bit7);
            *a = *a << *b;
            break;
        }

        case 1: {
            u8 bit0 = *a & 1;
            push_bit(&pflags, bit0);
            *a = *a >> *b; // shift right
            break;
        }

        case 2: {
            u8 old_c = pflags & 1;
            bool set = *a & 0x80; // and with 0x80 will give you the most signficant bit
            *a = *a << 1;
            *a |= old_c;
            push_bit(&pflags, (u8)set); // rol
            break;
        }


        case 3: {
            u8 old_c = pflags & 1;
            u8 set = *a & 1;
            *a = *a >> 1;
            *a |= (old_c << 7); // ror
            push_bit(&pflags, set);
            break;
        }
    }
}


#define INCDEC 0x0
#define ADDSUB 0x1
#define BITWISE 0x2
#define SHIFTING 0x3
#define CMP 0x4
#define BIT 0x5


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


        case BIT: {
            u8 res = *a & *b;
            u8 v_f = res & 0x40;
            u8 n_f = res & 0x80;
            u8 z_f = 0;
            if (res == 0)
                z_f = 1;

            if (z_f) 
                pflags |= z_f;
            else 
                pflags &= ~PF_Z;

            if (v_f) 
                pflags |= v_f;
            else
                pflags &= ~PF_V;


            if (n_f)
                pflags |= n_f
            else
                pflags &= ~PF_N;
        }

        default: {
            break;
        }
    } 
}