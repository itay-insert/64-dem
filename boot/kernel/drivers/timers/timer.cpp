#include "uint_definitions.h"
#include "x86-64/ports.h"
#include "x86-64/paging.h"
#include "x86-64/acpi.h"
#include "x86-64/memory/memory.h"
#include "drivers/display/vga.h"
#include "drivers/timers/timer.hpp"
#include "drivers/timers/pm.hpp"
#include "drivers/timers/hpet.hpp"
#include "drivers/devices.hpp"

extern u64 timeradd;

void SimpleTimer::Timer_init(PM_ret desc, const char *name, const char *sign) {
    io_device device = {0};
    device.pci = false;
    device.pci_address = {0};
    device.size = 0x1000;
    device.type = DEVICE_TYPE_TIMER;
    device.vendor = name;

    u64 addr = desc.io_base;
    Mode = desc.code;
    if (Mode == MMIO) {
        device.io = false;
        Timer_base = addr + BASE;
        device.io_base = Timer_base;
        increase_iodevices(device);
        create_mapping(Timer_base, addr, 1, 0x13, KernelPML4);
        flush_pages(Timer_base, 1);
        printf("Kernel: %s is MMIO, mapped to virtual address: 0x%lx\n", name, Timer_base);
    } else {
        Timer_base = addr;
        device.io = true;
        device.io_base = Timer_base;
        increase_iodevices(device);
        printf("Kernel: %s is port IO, starts at IO address: 0x%w\n", name, (u16)Timer_base);
    }
    strcpy(signature, sign);
}


Timer::Timer() {

    const char *signs[] = {
        "FACP",
        "HPET"
    };

    const char *names[] = {
        "PM timer",
        "HPET"
    };

    
    for (int i = 0; i < 2; i++) {
        ACPI_ret ret = ACPI_discovery(signs[i]);
        if (ret.status != 0) {
            printf("Kernel: %s not found\n", names[i]);
        } else {
            if (memcmp(signs[i], "FACP", 4) == 0) {
                FADT *fadt = ret.table.table0;
                Src = new PMTimer;
                Src->hw.Timer_init(ret.simple_timer, names[i], signs[i]);
                Src->max_ticks = (fadt->flags & (1u << 8)) ? 0xFFFFFFFF : 0x00FFFFFF;
                break;
            } else if (memcmp(signs[i], "HPET", 4) == 0) {
                HPET *hpet = new HPET;
                hpet->hw.Timer_init(ret.simple_timer, names[i], signs[i]);
                hpet->init();
                Src = hpet;
                break;
            } 
        }
    }
    

}

static void wait_ticks(TimerSource &timer, u64 target) {
    u64 previous = timer.read();
    u64 elapsed = 0;

    while (elapsed < target) {
        const u64 current = timer.read();
        elapsed += (current - previous) & timer.max_ticks;
        previous = current;
        __asm__ volatile("pause");
    }
}

void wait_ms(TimerSource &timer, u64 ms) {
    wait_ticks(timer, (timer.read_freq() * ms + 999) / 1000);
}


extern "C" void sleep_ms(u64 ms) {
    Timer *timer = (Timer *)timeradd;
    TimerSource *source = timer->Src;

    wait_ms(*source, ms);
}

extern "C" u64 read_freq() {
    Timer *timer = (Timer *)timeradd;
    TimerSource *source = timer->Src;

    u64 freq = source->read_freq();
    return freq;
}


extern "C" u64 timer_read() {
    Timer *timer = (Timer *)timeradd;
    TimerSource *source = timer->Src;

    u64 current_tick = source->read();
    return current_tick;
}


extern "C" u64 get_max_ticks() { 
    Timer *timer = (Timer *)timeradd;
    TimerSource *source = timer->Src;

    return source->max_ticks;
}



static u64 platform_ticks(TimerSource &source) {
    static u64 extended_ticks;
    u64 previous = __atomic_load_n(&extended_ticks, __ATOMIC_RELAXED);
    u64 current;
    do {
        current = previous + ((source.read() - previous) & source.max_ticks);
    } while (!__atomic_compare_exchange_n(&extended_ticks, &previous, current,
                                          false, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
    return current;
}

extern "C" void timer_sample_counter(void) {
    // Sample short hardware counters between calls to plat_ms() so wraps are counted.
    platform_ticks(*reinterpret_cast<Timer *>(timeradd)->Src);
}

extern "C" u32 plat_ms(void) {
    TimerSource &source = *reinterpret_cast<Timer *>(timeradd)->Src;
    const u64 ticks = platform_ticks(source);
    const u64 frequency = source.read_freq();
    return static_cast<u32>((ticks / frequency) * 1000 +
                            (ticks % frequency) * 1000 / frequency);
}

extern "C" void udelay(u32 us) {
    TimerSource &source = *reinterpret_cast<Timer *>(timeradd)->Src;
    constexpr u64 microseconds_per_second = 1000000;
    const u64 frequency = source.read_freq();
    const u64 whole_ticks = (frequency / microseconds_per_second) * us;
    const u64 fractional_ticks = (frequency % microseconds_per_second) * us;
    const u64 target = whole_ticks +
        (fractional_ticks + microseconds_per_second - 1) / microseconds_per_second;
    wait_ticks(source, target);
}
