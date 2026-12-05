#include "drivers/keyboard/key_codes.h"
#include <assert.h>
#include <stdio.h>
#include "drivers/keyboard/hid.hpp"
#include "drivers/keyboard/ps2.hpp"
#include "drivers/acpiPM.hpp"
GlobalKeyboard *globalkeyboard = nullptr;
u64 acpiadd = 0;
u64 timeradd = 0;
static u32 now_ms;
extern "C" u32 plat_ms() { return now_ms; }
extern "C" void interrupt_idle() {}
extern "C" void usb_keyboard_hotplug() {}
// Hardware discovery is excluded from this report decoder test.
void HIDK::init() {}
void PS2K::init() {}
void AcpiPM::AcpiReset() { assert(false); }
void AcpiPM::AcpiShutDown() { assert(false); }

static void test_repeat(GlobalKeyboard &buffers) {
    HIDK hid;
    buffers.scancode_top = buffers.ascii_top = 0;
    now_ms = 1000;
    hid.process_report({0, 0, {0x4f}});
    now_ms += 249;
    hid.process_report({0, 0, {0x4f}}); // A duplicate report does not reset the timer.
    hid.poll_repeat();
    assert(buffers.scancode_top == 2 && buffers.ascii_top == 1);
    ++now_ms;
    hid.poll_repeat();
    hid.poll_repeat();
    assert(buffers.scancode_top == 4 && buffers.ascii_top == 2);
    assert(u8(buffers.buffer[2]) == 0xe0 && u8(buffers.buffer[3]) == 0x4d);
    assert(u8(buffers.ascii[1]) == DEM_KEY_RIGHT);
    now_ms += 49;
    hid.poll_repeat();
    assert(buffers.ascii_top == 2);
    ++now_ms;
    hid.poll_repeat();
    assert(buffers.ascii_top == 3);
    hid.process_report({0, 0, {}});
    now_ms += 100;
    hid.poll_repeat();
    assert(buffers.scancode_top == 8 && u8(buffers.buffer[7]) == 0xcd);
    assert(buffers.ascii_top == 3);

    now_ms = 0xffffffffu - 100;
    hid.process_report({0, 0, {4}});
    now_ms += 249;
    hid.process_report({2, 0, {4}}); // Repeat uses the current Shift state.
    hid.poll_repeat();
    assert(buffers.ascii_top == 4 && buffers.ascii[3] == 'a');
    ++now_ms;
    hid.poll_repeat();
    assert(buffers.ascii_top == 5 && buffers.ascii[4] == 'A');
    hid.process_report({2, 0, {1, 1, 1, 1, 1, 1}});
    now_ms += 100;
    hid.poll_repeat();
    assert(buffers.ascii_top == 5);
    hid.process_report({2, 0, {4}});
    hid.poll_repeat();
    assert(buffers.ascii_top == 6 && buffers.ascii[5] == 'A');
    hid.process_report({0, 0, {0x39}}); // Caps Lock does not repeat.
    const int scancodes = buffers.scancode_top;
    now_ms += 250;
    hid.poll_repeat();
    assert(buffers.scancode_top == scancodes);
}

int main() {
    GlobalKeyboard buffers;
    globalkeyboard = &buffers;
    HIDK hid;
    GlobalKeyboard *base = globalkeyboard;
    hid.process_report({0, 0, {4}}); // A press
    assert(base->scancode_top == 1 && u8(base->buffer[0]) == 0x1e);
    assert(base->ascii_top == 1 && base->ascii[0] == 'a');
    hid.process_report({0, 0, {4}}); // Held, no duplicate press
    assert(base->scancode_top == 1);
    hid.process_report({0, 0, {1,1,1,1,1,1}}); // Rollover preserves held state
    assert(base->scancode_top == 1);
    hid.process_report({0, 0, {}});
    assert(u8(base->buffer[1]) == 0x9e && base->ascii_top == 1);
    hid.process_report({2, 0, {4,5}}); // Shift + A + B
    assert(base->ascii[1] == 'A' && base->ascii[2] == 'B');
    int count = base->scancode_top;
    hid.process_report({2, 0, {5,4}}); // Slots may be reordered
    assert(base->scancode_top == count);
    hid.process_report({0, 0, {}});
    hid.process_report({0, 0, {0x39}}); // Caps lock
    hid.process_report({0, 0, {}});
    hid.process_report({0, 0, {4,4}}); // Duplicate usage emits once
    assert(base->ascii[3] == 'A' && base->ascii_top == 4);
    hid.process_report({0, 0, {}});
    hid.process_report({2, 0, {4}}); // Caps + Shift => lowercase
    assert(base->ascii[4] == 'a');
    hid.process_report({0, 0, {}});
    count = base->scancode_top;
    hid.process_report({0, 0, {0x4f}}); // Right arrow, E0 4D
    assert(u8(base->buffer[count]) == 0xe0 && u8(base->buffer[count+1]) == 0x4d);
    assert(base->ascii_top == 6 && u8(base->ascii[5]) == DEM_KEY_RIGHT);
    hid.process_report({0, 0, {}});
    hid.process_report({0, 0, {0x53}}); // Num lock
    hid.process_report({0, 0, {0x59}});
    assert(base->ascii[6] == '1');
    hid.process_report({0, 0, {}});
    base->scancode_top = 255;
    base->ascii_top = 255;
    hid.process_report({0, 0, {4}});
    assert(base->scancode_top == 0 && base->ascii_top == 0);
    assert(base->ascii[255] == 'A');
    test_repeat(buffers);
    puts("HID keyboard report tests passed");
}
