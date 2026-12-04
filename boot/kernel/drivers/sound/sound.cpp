#include "drivers/sound/sound.hpp"
#include "drivers/sound/sb16.hpp"
#include "drivers/sound/ac97.hpp"
#include "drivers/display/vga.h"

SoundDevice *sdev = nullptr;

int sound_init(void) {
    sdev = new AC97[1];
    return 0;
}