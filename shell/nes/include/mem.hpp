#pragma once


#include "uint_definitions.h"
#include <stdbool.h>

#include "memdef.hpp"

extern u8 memory[0x10000];
extern memory_watch_t wacthers[0x10000];


static inline u8 read_mem(u16 index) {
    u8 premissions = watchers[index].premissions;
    if (premissions & R) {
        watchers[index].rw = false;
        return memory[index];
    } else
        return 0; // return the value from memory if the R premission is set to the current address
        // else return 0
}



static inline void write_mem(u16 index, u8 val) {
    u8 premissions = watchers[index].premissions;
    if (premissions & W) {
        memory[index] = val;
        watchers[index].rw = true;
    }
}


static inline u16 load_u16(u64 address) {
    u16 *ptr = (u16 *)address;
    return *ptr;
}



static inline bool can_read(u16 index) {
    return (wacthers[index].premissions & R);
} // No need to cast to bool with (bool *) because this conditional automatically 
// turns into a bool when compiled because of the static inline bool function 
// definition


static inline bool can_read16(u16 index) {
    return (can_read(index) && can_read(index+1));
}

static inline u16 load_16(u16 index) {
    return can_read16(index) ? load_u16(&memory[index]) : 0;
}