#pragma once


#include "drivers/sound/sound.hpp"
#include "drivers/sound/ac97_internal.h"


class HDA : public SoundDevice {
    private:
        struct pcidev device;

        static void HDA_find_callback(const PCI_ret *device, void *context);
    
    
    public:
        void stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) override;
        bool poll_stop(void) override;
        void set_volume(u32 amt) override;
        u32 get_vol(void) override;
        void stop_playback(void) override;
        HDA();
};
