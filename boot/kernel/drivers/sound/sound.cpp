#include "drivers/sound/sound.hpp"
#include "drivers/sound/sb16.hpp"
#include "drivers/sound/ac97.hpp"
#include "drivers/display/vga.h"
#include "drivers/sound/hda.hpp"
#include "x86-64/memory/memory.h"
#include "x86-64/memory/kmalloc.h"
#include "x86-64/memory/malloc.h"

SoundDevice *sdev = nullptr;

int sound_init(void) {
    printf("Checking SB16 support...\n");
    static SB16 sb16;
    if (sb16.found) {
        sdev = &sb16;
    } else {
        printf("No SB16 support, checking AC'97 support\n");
        static AC97 ac97;
        if (ac97.found) {
            sdev = &ac97;
        } else {
            printf("No AC'97 support, checking HD Audio support\n");
            static HDA hda;
            if (hda.found)
                sdev = &hda;
        }
    }

    if (!sdev) {
        printf("No PCM audio device found\n");
        return -1;
    }
    printf("Audio device found and is: %s\n", sdev->vendor);
    return 0;
}

static bool muted;
static u32 volume;

u32 sample_rate_hz(SampleRate rate) {
    static constexpr u32 rates[] = {8000, 11025, 16000, 22050, 32000, 44100, 48000};
    const u8 index = static_cast<u8>(rate);
    return index < sizeof(rates) / sizeof(rates[0]) ? rates[index] : 0;
}

void free_sound_buffer(void *buffer) {
    if (!buffer)
        return;
    if (reinterpret_cast<u64>(buffer) < 0xFFFF800000000000ULL)
        free(buffer, false);
    else
        kfree(buffer);
}

i16 *copy_stereo_pcm(u8 mode, bool stereo, void *buffer, u64 length, u64 &pcm_bytes) {
    const u64 channels = stereo ? 2 : 1;
    const u64 frames = length / (channels * (mode == BIT16 ? 2 : 1));
    i16 *pcm = nullptr;
    if (frames && frames <= UINT64_MAX / 4) {
        pcm_bytes = frames * 4;
        pcm = static_cast<i16 *>(kmalloc(pcm_bytes));
    }
    if (pcm) {
        const u8 *src = static_cast<const u8 *>(buffer);
        if (mode == BIT8) {
            for (u64 i = 0; i < frames; i++) {
                pcm[2 * i] = (src[i * channels] - 128) * 256;
                pcm[2 * i + 1] = (src[i * channels + channels - 1] - 128) * 256;
            }
        } else if (stereo) {
            memcpy(pcm, src, pcm_bytes);
        } else {
            for (u64 i = 0; i < frames; i++) {
                const u16 sample = src[2 * i] | (src[2 * i + 1] << 8);
                pcm[2 * i] = pcm[2 * i + 1] = static_cast<i16>(sample);
            }
        }
    }
    free_sound_buffer(buffer);
    return pcm;
}

extern "C" void set_volume(u32 amt) {
    if (amt > 100)
        amt = 100;
    if (muted)
        volume = amt;
    else if (sdev)
        sdev->set_volume(amt);
}

extern "C" void stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) {
    const u8 frame_bytes = (stereo ? 2 : 1) * (mode == BIT16 ? 2 : 1);
    length -= length % frame_bytes;
    if (!sdev || !buffer || !length || !sample_rate_hz(hz) ||
        (mode != BIT8 && mode != BIT16) || !sdev->poll_stop()) {
        free_sound_buffer(buffer);
        return;
    }
    if (muted) {
        muted = false;
        set_volume(volume);
    }
    sdev->stream(hz, mode, stereo, buffer, length);
}

extern "C" bool poll_stop(void) {
    return !sdev || sdev->poll_stop();
}

extern "C" u32 get_volume(void) {
    if (!sdev)
        return 0;
    return muted ? volume : sdev->get_vol();
}

void SoundDevice::get_vendor(void *buffer) {
    if (buffer)
        memcpy(buffer, vendor, sizeof(vendor));
}

extern "C" void get_vendor(void *buffer) {
    if (sdev)
        sdev->get_vendor(buffer);
    else if (buffer)
        memcpy(buffer, "NONE", 5);
}

pci_address_snd SoundDevice::get_pci(void) {
    return {pci, addr};
}

extern "C" pci_address_snd get_snd_pci(void) {
    return sdev ? sdev->get_pci() : pci_address_snd{};
}

extern "C" void stop_playback(void) {
    if (!sdev)
        return;
    sdev->stop_playback();
    if (muted)
        return;
    volume = get_volume();
    set_volume(0);
    muted = true;
}
