#pragma once


#include "uint_definitions.h"

#define BIT8 0
#define BIT16 1


enum class SampleRate : u8 {
    Hz8000 = 0,
    Hz11025 = 1,
    Hz16000 = 2,
    Hz22050 = 3,
    Hz32000 = 4,
    Hz44100 = 5,
    Hz48000 = 6
};


class SoundDevice {
    public:
        char vendor[5];
        bool found;
        virtual void stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) = 0;
        virtual bool poll_stop(void) = 0;
};


extern SoundDevice *sdev;
int sound_init(void);

