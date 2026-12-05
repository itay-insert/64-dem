#pragma once


#include "drivers/sound/sound.hpp"

typedef struct {
    u16 io_base;
    bool found;
    bool legacy;
} sb16;


class SB16 : public SoundDevice {
    private:
        sb16 device;

        bool sb16_init(sb16 *dev);

    public:
        void stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) override;
        bool poll_stop(void) override;
        void set_volume(u32 amt) override;
        u32 get_vol(void) override;
        void stop_playback(void) override;
        SB16();
};


