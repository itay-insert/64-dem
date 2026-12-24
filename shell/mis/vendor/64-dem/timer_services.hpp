#pragma once


#include "stdio.h"


static inline u64 timer_read_freq(void) {
    return read_freq();
}


static inline u64 read_timer(void) {
    return timer_read();
}