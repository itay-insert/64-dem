#include "drivers/sound/sound.hpp"
#include "drivers/sound/sb16.hpp"
#include "drivers/sound/ac97.hpp"
#include "drivers/display/vga.h"

SoundDevice *sdev = nullptr;

int sound_init(void) {
    sdev = new SB16[1];
    if (!sdev->found) {
        delete[] sdev;
        sdev = new AC97[1];
    }
    return 0;
}



extern "C" void stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) {
    sdev->stream(hz, mode, stereo, buffer, length);
}

extern "C" bool poll_stop(void) {
    return sdev->poll_stop();
}