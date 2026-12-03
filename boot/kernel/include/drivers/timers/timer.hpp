#pragma once
#include "x86-64/acpi.h"


class SimpleTimer {
    public:
        u64 Timer_base;
        int Mode;
        char signature[5];
        void Timer_init(PM_ret desc, const char *name, const char *sign);
};

class TimerSource {
    public:
        u64 max_ticks; 
        virtual u64 read() = 0;
        virtual u64 read_freq() = 0;
        SimpleTimer hw;
};

class Timer {
    public: 
        TimerSource *Src;
        Timer();
};


void wait_ms(TimerSource& timer, u64 ms);
extern "C" void sleep_ms(u64 ms);
extern "C" u32 plat_ms(void);
extern "C" void udelay(u32 us);
