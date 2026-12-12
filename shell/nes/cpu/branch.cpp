#include "uint_definitions.h"

extern u8 pflags;
extern u16 pc;

static inline void set_pc(bool rel, u16 val) {
    if (!rel) 
       pc = val;
    else if (rel)
       pc += val;
}


#define PF_C (1 << 0)
#define PF_Z (1 << 1)
#define PF_V (1 << 6)
#define PF_N (1 << 7)

void branch(u8 op, bool rel, u16 val) {
    bool neg = pflags & PF_N;
    bool v_flag = pflags & PF_V;
    bool zero = pflags & 2;
    bool carry = pflags & 1;

    switch (op) {

        case 0: {
           set_pc(false, val); // unconditional branch
           break;
        }


        case 1: {
            if (carry)
               set_pc(rel, val); // jc
            break;
        }


        case 2: {
            if (!carry)
               set_pc(rel, val); // jnc
            break;
        }


        case 3: {
            if (zero)
               set_pc(rel, val); // jz
            break;
        }
  
       
        case 4: {
            if (!zero)
               set_pc(rel, val); // jnz
            break;
        }
    

        case 5: {
            if (neg)
                set_pc(rel, val); // jn
            break;
        }


        case 6: {
            if (!neg)
                set_pc(rel, val); // jnn
            break;
        }


        case 7: {
            if (v_flag)
                set_pc(rel, val); // jo
            break;
        }


        case 8: {
            if (!v_flag)
                set_pc(rel, val); // jno
            break;
        }

        default: {
            break;
        }
 
    }



}
            
       