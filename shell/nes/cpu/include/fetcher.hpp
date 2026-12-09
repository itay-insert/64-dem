#pragma once

#include "uint_definitions.h"
#include "cpudef.hpp"

#define BASE 0
#define CYCLE 1
#define BYTES 2
#define ADDR 3


class fetcher {
    private:
        bool base_looping;
        bool cycle_looping;
        bool bytes_looping;
        bool addr_looping;

        u8 base_count;

        u8 base;
        u8 base_add;

        u8 cycle_count;
        u8 cycle;


        u8 bytes_count;
        u8 bytes;


        u8 addr_count;
        u8 addr;


        u8 base_index;
        u8 cycle_index;
        u8 bytes_index;
        u8 addr_index;

        void fetch_instruction(u8 bytes, u8 *ptr) const;
        bool fetch_match(execption_descriptor_t *exception, u8 Base, u8 current_base, u8 current_cycle, u8 current_bytes, u8 current_addr) const;
        u8 static_fetch(u8 *Base, u8 *Count, bool *Looping, u8 *ptr, u8 *index) const;
        u8 general_purpose_fetch(u8 mode) const;
        u8 fetch_current_base(void) const;
        u8 fetch_current_cycle(void) const;
        u8 fetch_current_bytes(void) const;
        u8 fetch_current_addr(void) const;
        execption_descriptor_t fetch_exeception(u8 Base) const;
        
        
        
    public:
        void fetch_pattern(pattern_descriptor_t desc, u8 *cycles, u8 *addressing_mode, u8 *Base, u8 *Bytes);
        fetcher();


};
