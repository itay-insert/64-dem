#include "fetcher.hpp"
#include "mem.hpp"

extern u16 pc;


fetcher::fetcher() {
    base_looping = false;
    cycle_looping = false;
    bytes_looping = false;
    addr_looping = false;
}


inline void fetcher::fetch_instruction(u8 bytes, u8 *ptr) const {
    for (u8 i = 0; i < bytes; i++) { 
        ptr[i] = read_mem(pc);
        pc++;
    }
}


inline bool fetcher::fetch_match(execption_descriptor_t *exception, u8 Base, u8 current_base, u8 current_cycle, u8 current_bytes, u8 current_addr) const {
    if (Base == current_base) {
        exception->addressing_mode = current_addr;
        exception->base = Base;
        exception->bytes = current_bytes;
        exception->cycles = current_cycle;
        exception->found = true;
        return true;
    } else {
        *exception = {};
        return false;
    }

}


inline u8 fetcher::static_fetch(u8 *Base, u8 *Count, bool *Looping, u8 *ptr, u8 *index) const {
    static_again:

    if (*Looping) {
        if (*Count == 0) {
            *Looping = false;
            goto static_again;
        }

        *Count = (*Count - 1);
        return *Base;
    } else {
        u16 end_word = (u16)ptr[*index] | ((u16)ptr[*index+1] << 8);
        u8 current_base;

        if (end_word != 0xFFFF) {
            current_base = ptr[*index];
            *index = (*index + 1);
        } else
            current_base = 0xFF;


        return current_base;
    }


    return 0xFF;
}


inline u8 fetcher::general_purpose_fetch(u8 mode) const {
    switch (mode) {
        case BASE: {
            base_again:

            if (base_looping) {
                if (base_count == 0) {
                    base_looping = false;
                    goto base_again;
                }

                u8 current_base = base;
                base_count--;
                base += base_add;
                return current_base;
            } else {
                u16 end_word = (u16)execptions[base_index] | ((u16)execptions[base_index+1] << 8);
                u8 current_base;

                if (end_word != 0xFFFF) {
                    current_base = execptions[base_index];
                    base_index++;
                } else 
                    current_base = 0xFF;

                return current_base;
            }
        }


        case CYCLE: {
            return static_fetch(&cycle, &cycle_count, &cycle_looping, &execptions_cycles, &cycle_index);
        }

        case BYTES: {
            return static_fetch(&bytes, &bytes_count, &bytes_looping, &execptions_bytes, &bytes_index);
        }


        case ADDR: {
            return static_fetch(&addr, &addr_count, &addr_looping, &execptions_addressing_modes, &addr_index);
        }


        default: {
            return 0xFF;
        }
    }
}


inline u8 fetcher::fetch_current_base(void) const {
    if (execptions[base_index] == PATTERN_OP && execptions[base_index+1] != PATTERN_OP && !base_looping) {
        base_looping = true;
        base = execptions[base_index+1];
        base_add = execptions[base_index+2];
        base_count = execptions[base_index+3];
        base_index += 4;
        return general_purpose_fetch(BASE);
    } 

    return general_purpose_fetch(BASE);
}


inline u8 fetcher::fetch_current_cycle(void) const {
    if (execptions_cycles[cycle_index] == PATTERN_OP && execptions_cycles[cycle_index+1] != PATTERN_OP && !cycle_looping) {
        cycle_looping = true;
        cycle = execptions_cycles[cycle_index+1];
        cycle_count = execptions_cycles[cycle_index+2];
        cycle_index += 3;
        return general_purpose_fetch(CYCLE);
    }

    return general_purpose_fetch(CYCLE);
}


inline u8 fetcher::fetch_current_bytes(void) const {
    if (execptions_bytes[bytes_index] == PATTERN_OP && execptions_bytes[bytes_index+1] != PATTERN_OP && !bytes_looping) {
        bytes_looping = true;
        bytes = execptions_bytes[bytes_index+1];
        bytes_count = execptions_bytes[bytes_index+2];
        bytes_index += 2;
        return general_purpose_fetch(BYTES);
    }

    return general_purpose_fetch(BYTES);
}



inline u8 fetcher::fetch_current_addr(void) const {
    if (execptions_addressing_modes[addr_index] == PATTERN_OP &&
        execptions_addressing_modes[addr_index+1] != PATTERN_OP &&
    !addr_looping) {
        addr_looping = true;
        addr = execptions_addressing_modes[addr_index+1];
        addr_count = execptions_addressing_modes[addr_index+2];
        addr_index += 2;
        return general_purpose_fetch(ADDR);
    }

    return general_purpose_fetch(ADDR);
}


inline execption_descriptor_t fetcher::fetch_exeception(u8 Base) const {
    execption_descriptor_t execption = {0};
    
    // reset indexes
    base_index = 0;
    cycle_index = 0;
    bytes_index = 0;
    addr_index = 0;

    // reset loop values
    base_looping = false;
    cycle_looping = false;
    bytes_looping = false;
    addr_looping = false;


    base = 0xFF;
    base_add = 0;
    base_count = 0;


    cycle = 0xFF;
    cycle_count = 0;


    bytes = 0xFF;
    bytes_count = 0;


    addr = 0xFF;
    addr_count = 0;


    u16 end_word = (u16)execptions[base_index] | ((u16)execptions[base_index+1] << 8);
    while (end_word != 0xFFFF) {
        u8 current_base = fetch_current_base();
        u8 current_cycle = fetch_current_cycle();
        u8 current_bytes = fetch_current_bytes();
        u8 current_addr = fetch_current_addr();
        
        if (fetch_match(&execption, Base, current_base, current_cycle, 
        current_bytes, current_addr))
            return execption;
    }

    execption.found = false;
    return execption;
}


void fetcher::fetch_pattern(pattern_descriptor_t desc, u8 *cycles, u8 *addressing_mode, u8 *Base, u8 *Bytes) {
    u8 pattern = desc.pattern_index;
    *Bytes = 0;
    *addressing_mode = IMPLIED;
    *cycles = 0;

    switch (pattern) {

        case PATTERN0: {
            *Base = desc.base;
            *Bytes = Pattern0_lens[desc.base_index];
            *cycles = Pattern0_Time[desc.base_index];
            *addressing_mode = Pattern0_addressing_modes[desc.base_index];
            return;
        }


        case PATTERN1: {
            *Base = desc.base;
            *Bytes = Pattern1+bytes[desc.base_index];
            *cycles = Pattern1_Time[desc.base_index];
            *addressing_mode = Pattern1_addressing_modes[desc.base_index];
            return;
        }


        case PATTERN2: {
            *Base = desc.base;
            *Bytes = Pattern2_lens[desc.base_index];
            *cycles = Pattern2_Time[desc.base_index];
            *addressing_mode = Pattern2_addressing_modes[desc.base_index];
            return;
        }


        case PATTERN3: {
            *Base = desc.base;
            *Bytes = Pattern3_lens[desc.base_index];
            *cycles = Pattern3_Time[desc.base_index];
            *addressing_mode = Pattern3_addressing_modes[desc.base_index];
            return;
        }


        case PATTERN4: {
            *Base = desc.base;
            *Bytes = Pattern4_lens[desc.base_index];
            *cycles = Pattern4_Time[desc.base_index];
            *addressing_mode = Pattern4_addressing_modes[desc.base_index];
            return;
        }


        case PATTERN5: {
            *Base = desc.base;
            *Bytes = Pattern5_lens[desc.base_index];
            *cycles = Pattern5_Time[desc.base_index];
            *addressing_mode = Pattern5_addresing_modes[desc.base_index];
            return;
        }


        case PATTERN_INVALID: {
            execption_descriptor_t exception = fetch_exeception(desc.base);
            if (!exception.found) {
                *Base = 0xEA; // classify as a NOP if no exception found
                *cycles = 2;
                *addressing_mode = IMPLIED;
                *Bytes = 1;
                return;
            }


            *Base = exception.base; // store base, bytes, cycles, addressing-mode
            *bytes = exception.bytes;
            *cycles = exception.cycles;
            *addressing_mode = exception.addressing_mode;
            return;
        }


        default: {
            *Base = 0xEA; // classify as a NOP if no valid path taken
            *cycles = 2;
            *addressing_mode = IMPLIED;
            *Bytes = 1;
            return;
        }


    }
}
