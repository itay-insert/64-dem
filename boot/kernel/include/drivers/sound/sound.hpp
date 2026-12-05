#pragma once


#include "uint_definitions.h"
#include "drivers/pci/pci.h"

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


typedef struct {
    bool pci;
    pci_address_t address;
} pci_address_snd;


class SoundDevice {
    public:
        char vendor[5];
        bool found;
        bool pci;
        pci_address_t addr;
        void get_vendor(void *buffer);
        pci_address_snd get_pci(void);
        virtual void stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) = 0;
        virtual bool poll_stop(void) = 0;
        virtual void set_volume(u32 amt) = 0;
        virtual u32 get_vol(void) = 0;
        virtual void stop_playback(void) = 0;
};


u32 sample_rate_hz(SampleRate rate);
void free_sound_buffer(void *buffer);
i16 *copy_stereo_pcm(u8 mode, bool stereo, void *buffer, u64 length, u64 &pcm_bytes);

extern SoundDevice *sdev;
int sound_init(void);

