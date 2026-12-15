#pragma once


#include "uint_definitions.h"
#include <stdbool.h>

#include "memdef.hpp"

extern u8 memory[0x10000];
extern memory_watch_t watchers[0x10000];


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
    return (watchers[index].premissions & R);
} // No need to cast to bool with (bool *) because this conditional automatically 
// turns into a bool when compiled because of the static inline bool function 
// definition


static inline bool can_read16(u16 index) {
    return (can_read(index) && can_read(index+1));
}

static inline u16 load_16(u16 index) {
    if (!can_read16(index))
        return 0;

    u8 low = read_mem(index);
    u8 high = read_mem(index + 1);
    return low | ((u16)high << 8);
}



static inline bool watchers_written(u16 index) {
    return watchers[index].rw;
}


static inline void watchers_set_write_status(u16 index, bool status) {
    watchers[index].rw = status;
}