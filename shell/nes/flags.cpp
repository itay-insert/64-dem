#include "uint_definitions.h"
#include "flags.hpp"

#define PF_C (1 << 0)
#define PF_Z (1 << 1)
#define PF_I (1 << 2)
#define PF_D (1 << 3)
#define PF_B (1 << 4)
#define PF_V (1 << 6)
#define PF_N (1 << 7)

u8 pflags = 0;

void set_Flags(u8 op) {
        
    switch (op) {
    
        case CLC: {
            pflags &= ~PF_C;
            break;
        }

        case CLD: {
            pflags &= ~PF_D;
            break;
        }


        case CLI: {
            pflags &= ~PF_I;
            break;
        }


        case CLV: {
            pflags &= ~PF_V;
            break;
        }


        case SEC: {
            pflags |= PF_C;
            break;
        }

        case SED: {
            pflags |= PF_D;
            break;
        }


        case SEI: {
            pflags |= PF_I;
            break;
        }

    }
}