#pragma once


#include "uint_definitions.h"

static inline void store_8(u8 val, u64 address) {
    u8 *ptr = (u8 *)address;
    *ptr = val;
}


static inline void store_16(u16 val, u64 address) {
    u16 *ptr = (u16 *)address;
    *ptr = val;
}

static inline void store_32(u32 val, u64 address) {
    u32 *ptr = (u32 *)address;
    *ptr = val;
}

static inline void store_64(u64 val, u64 address) {
    u64 *ptr = (u64 *)address;
    *ptr = val;
}



static inline u8 load_8(u64 address) {
    u8 *ptr = (u8 *)address;
    return *ptr;
}


static inline u16 load_16(u64 address) {
    u16 *ptr = (u16 *)address;
    return *ptr;
}


static inline u32 load_8(u64 address) {
    u32 *ptr = (u32 *)address;
    return *ptr;
}


static inline u64 load_8(u64 address) {
    u64 *ptr = (u64 *)address;
    return *ptr;
}
