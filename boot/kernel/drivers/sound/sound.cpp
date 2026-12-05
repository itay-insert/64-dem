#include "drivers/sound/sound.hpp"
#include "drivers/sound/sb16.hpp"
#include "drivers/sound/ac97.hpp"
#include "drivers/display/vga.h"
#include "drivers/sound/hda.hpp"
#include "x86-64/memory/memory.h"


SoundDevice *sdev = nullptr;
extern bool bios_boot;

int sound_init(void) {
    if (!bios_boot)
        goto skip_sb;

    printf("Checking SB16 support...\n");
    sdev = new SB16[1];
    if (!sdev->found) {
        delete[] sdev;
        printf("no SB16 support, ");
        skip_sb:
        printf("checking AC'97 support\n");
        sdev = new AC97[1];
        if (!sdev->found) {
            printf("no AC'97 support, checking intel hda support\n");
            delete[] sdev;
            sdev = new HDA[1];
        }
    
    }

    printf("Audio device found and is: %s\n", sdev->vendor);
    return 0;
}

bool muted = false;
u32 volume = 0;


extern "C" void set_volume(u32 amt) {
    if (!muted)
        sdev->set_volume(amt);
    else
        volume = amt;
}

extern "C" void stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) {
    if (muted) {
        set_volume(volume);
        muted = false;
    }
    sdev->stream(hz, mode, stereo, buffer, length);
}

extern "C" bool poll_stop(void) {
    return sdev->poll_stop();
}

extern "C" u32 get_volume(void) {
    if (!muted)
        return sdev->get_vol();
    else
        return volume;
}


void SoundDevice::get_vendor(void *buffer) {
    if (!buffer)
        return;

    memcpy(buffer, vendor, 5);
}


extern "C" void get_vendor(void *buffer) {
    sdev->get_vendor(buffer);
}


pci_address_snd SoundDevice::get_pci(void) {
    pci_address_snd adrsnd = {0};
    adrsnd.pci = pci;
    adrsnd.address = addr;
    return adrsnd;
}



extern "C" pci_address_snd get_snd_pci(void) {
    return sdev->get_pci();
}

extern "C" void stop_playback(void) {
    sdev->stop_playback();
    volume = get_volume();
    set_volume(0);
    muted = true;
}