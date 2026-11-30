#include "uint_definitions.h"
#include "x86-64/memory/memory.h"
#include "drivers/keyboard/keyboard.hpp"
#include "drivers/keyboard/ps2.hpp"
#include "drivers/keyboard/hid.hpp"
#include "drivers/acpiPM.hpp"
#include "drivers/timers/timer.hpp"

extern u64 timeradd;
extern u64 acpiadd;
extern GlobalKeyboard *globalkeyboard;

GlobalKeyboard::GlobalKeyboard() {
    keyboards[0] = new PS2K;
    keyboards[0]->init();

    keyboards[1] = new HIDK;
    keyboards[1]->init();
    
}

volatile u64 keyboard_irq_count = 0;


void GlobalKeyboard::proccess_scancode(u8 scancode) {
    AcpiPM *Acpi = (AcpiPM *)acpiadd;
    
    if (scancode == 0x57) 
        Acpi->AcpiReset();
    else if (scancode == 0x58)
        Acpi->AcpiShutDown();

    
    buffer[scancode_top] = scancode;
    scancode_top++;
    if (scancode_top == 256)
        scancode_top = 0;

   
    keyboard_irq_count++;   
}


void GlobalKeyboard::proccess_ascii(char ch) {
    ascii[ascii_top] = ch;
    ascii_top++;
    if (ascii_top == 256)
        ascii_top = 0;
}

extern "C" void interrupt_idle();
extern "C" void usb_keyboard_hotplug();

bool timeout = false;
u64 target_tick = 0;


extern "C" u8 read_key(bool ascii, bool wait) {
    Timer *timer = (Timer *)timeradd;
    TimerSource *source = timer->Src;
    // get the timer

    if (timeout && source->read() < target_tick) {
        if (globalkeyboard) {
            memset(globalkeyboard->ascii, 0, 256);
            memset(globalkeyboard->buffer, 0, 256);
            // set input buffers to 0


            globalkeyboard->ascii_top = 0;
            globalkeyboard->former_ascii = 0;

            globalkeyboard->scancode_top = 0;
            globalkeyboard->former_scancode = 0;
        }

        return 0; // input timeout didn't finish
    }

    if (!globalkeyboard)
        return 0;
    timeout = false;
    // Shell input uses nonblocking read_key calls, so it must also drive
    // deferred hotplug work after a controller reports a port change.
    usb_keyboard_hotplug();

    if (ascii) {
        ascii_again:

        if (globalkeyboard->former_ascii != globalkeyboard->ascii_top) {
            u8 key = globalkeyboard->ascii[globalkeyboard->former_ascii];
            globalkeyboard->former_ascii = (globalkeyboard->former_ascii + 1) % 256;
            return key;
        } else if (wait) {
            while (globalkeyboard->former_ascii == globalkeyboard->ascii_top) {
                interrupt_idle();
                usb_keyboard_hotplug();
            }
            goto ascii_again;
        }
        return 0;
    } else if (!ascii) {
        scancode_again:

        if (globalkeyboard->former_scancode != globalkeyboard->scancode_top) {
            u8 key = globalkeyboard->buffer[globalkeyboard->former_scancode];
            globalkeyboard->former_scancode = (globalkeyboard->former_scancode + 1) % 256;
            return key;
        } else if (wait) {
            while (globalkeyboard->former_scancode == globalkeyboard->scancode_top) {
                interrupt_idle();
                usb_keyboard_hotplug();
            }
            goto scancode_again;
        }
        return 0;
    }
    return 0;
}



extern "C" void set_timeout(void) {
    Timer *timer = (Timer *)timeradd;
    TimerSource *source = timer->Src;

    timeout = true;

    u64 frameticks = (source->read_freq() * 200) / 1000;
    target_tick = (source->read() + frameticks) % source->max_ticks;

    // set 200 ms timeout


    if (!globalkeyboard)
        return;

    memset(globalkeyboard->ascii, 0, 256);
    memset(globalkeyboard->buffer, 0, 256);
    // set input buffers to 0


    globalkeyboard->ascii_top = 0;
    globalkeyboard->former_ascii = 0;

    globalkeyboard->scancode_top = 0;
    globalkeyboard->former_scancode = 0;


}