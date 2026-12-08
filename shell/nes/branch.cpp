#include "uint_definitions.h"

extern u8 pflags;
extern u16 pc;

static inline void set_pc(bool rel, u16 val) {
    if (!rel) 
       pc = val;
    else if (rel)
       pc += val;
}




void branch(u8 op, bool rel, u16 val) {
    bool zero = pflags & 2;
    bool carry = pflags & 1;

    switch (op) {

        case 0: {
           set_pc(false, val); // unconditional branch
           break;
        }


        case 1: {
            if (carry)
               set_pc(rel, val);
            break;
        }


        case 2: {
            if (!carry)
               set_pc(rel, val);
            break;
        }


        case 3: {
            if (zero)
               set_pc(rel, val);
            break;
        }
  
       
        case 4: {
            if (!zero)
               set_pc(rel, val);
            break;
        }
    

        default: {
            break;
        }
 
    }



}
            
       