#include "drivers/sound/sound.hpp"
#include "drivers/sound/sb16.hpp"

SoundDevice *sdev = nullptr;

int sound_init(void) {
    sdev = new SB16[1];
    return 0;
}