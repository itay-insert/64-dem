#include "doomgeneric.h"
#define malloc dem_alloc
#define free dem_free
#define realloc dem_realloc
#include "sys.h"
#undef malloc
#undef free
#undef realloc
#include "i_system.h"
#include "doomkeys.h"
#include <stdint.h>

extern char *arg;
extern void dem_vim_init(void);
extern int show_endoom;

void DG_SleepMs(uint32_t ms) {
    sleep_ms((u64)ms);
}

uint32_t DG_GetTicksMs(void) {
    return plat_ms();
}


void DG_Init(void) {
    if (!DG_ScreenBuffer)
        I_Error("DOOM: failed to allocate framebuffer");
}

void DG_DrawFrame(void) {
    static bool screen_ready;
    if (!screen_ready) {
        if (set_fb(DOOMGENERIC_RESX, DOOMGENERIC_RESY, DG_ScreenBuffer) != 0)
            I_Error("DOOM: failed to set up framebuffer");
        screen_ready = true;
    }
    sys_present();
}


void DG_SetWindowTitle(const char *title) {
    (void)title;
}



static const unsigned char scancode_map[128] = {
    [0x01] = KEY_ESCAPE,

    [0x02] = '1',
    [0x03] = '2',
    [0x04] = '3',
    [0x05] = '4',
    [0x06] = '5',
    [0x07] = '6',
    [0x08] = '7',
    [0x09] = '8',
    [0x0A] = '9',
    [0x0B] = '0',

    [0x0C] = KEY_MINUS,
    [0x0D] = KEY_EQUALS,
    [0x0E] = KEY_BACKSPACE,
    [0x0F] = KEY_TAB,

    [0x10] = 'q',
    [0x11] = 'w',
    [0x12] = 'e',
    [0x13] = 'r',
    [0x14] = 't',
    [0x15] = 'y',
    [0x16] = 'u',
    [0x17] = 'i',
    [0x18] = 'o',
    [0x19] = 'p',

    [0x1C] = KEY_ENTER,
    [0x1D] = KEY_FIRE,

    [0x1E] = 'a',
    [0x1F] = 's',
    [0x20] = 'd',
    [0x21] = 'f',
    [0x22] = 'g',
    [0x23] = 'h',
    [0x24] = 'j',
    [0x25] = 'k',
    [0x26] = 'l',

    [0x2A] = KEY_RSHIFT,
    [0x2C] = 'z',
    [0x2D] = 'x',
    [0x2E] = 'c',
    [0x2F] = 'v',
    [0x30] = 'b',
    [0x31] = 'n',
    [0x32] = 'm',
    [0x36] = KEY_RSHIFT,

    [0x38] = KEY_RALT,
    [0x39] = KEY_USE,

    [0x3B] = KEY_F1,
    [0x3C] = KEY_F2,
    [0x3D] = KEY_F3,
    [0x3E] = KEY_F4,
    [0x3F] = KEY_F5,
    [0x40] = KEY_F6,
    [0x41] = KEY_F7,
    [0x42] = KEY_F8,
    [0x43] = KEY_F9,
    [0x44] = KEY_F10,
    [0x57] = KEY_F11,
    [0x58] = KEY_F12
};


int decode_scancode(
    int raw,
    int* pressed,
    unsigned char* doom_key)
{
    if (!raw)
        return 0;

    // Detect extended scancodes (E0 prefix).
    int extended = ((raw & 0xFF00) == 0xE000);

    unsigned char code = raw & 0xFF;

    // Set 1: bit 7 indicates key release.
    *pressed = !(code & 0x80);

    // Remove release bit.
    code &= 0x7F;

    if (extended)
    {
        switch (code)
        {
            case 0x48: *doom_key = KEY_UPARROW;    break;
            case 0x50: *doom_key = KEY_DOWNARROW;  break;
            case 0x4B: *doom_key = KEY_LEFTARROW;  break;
            case 0x4D: *doom_key = KEY_RIGHTARROW; break;

            case 0x1C: *doom_key = KEY_ENTER; break;
            case 0x1D: *doom_key = KEY_FIRE;  break;
            case 0x38: *doom_key = KEY_RALT;  break;

            default:
                return 0;
        }

        return 1;
    }

    if (!scancode_map[code])
        return 0;

    *doom_key = scancode_map[code];

    return 1;
}


int DG_GetKey(int* pressed, unsigned char* key) {
    static bool extended;
    static unsigned pause_bytes;
    for (u8 code; (code = read_key(false, false)) != 0;) {
        if (pause_bytes) {
            --pause_bytes;
        } else if (code == 0xe1) {
            pause_bytes = 5;
            extended = false;
        } else if (code == 0xe0) {
            extended = true;
        } else {
            int raw = extended ? 0xe000 | code : code;
            extended = false;
            if (decode_scancode(raw, pressed, key))
                return 1;
        }
    }
    return 0;
}

static void DemReleaseScreen(void)
{
    restore_stdout();
    free(DG_ScreenBuffer);
    DG_ScreenBuffer = NULL;
    set_timeout();
}

int main(void)
{
    char *argv[] = { "doom", "-iwad", arg, NULL };
    int argc = arg && *arg ? 3 : 1;
    argv[argc] = NULL;

    dem_vim_init();
    show_endoom = 0;
    I_AtExit(DemReleaseScreen, true);
    doomgeneric_Create(argc, argv);
    for (;;)
        doomgeneric_Tick();
}
