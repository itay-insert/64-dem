#include "drivers/sound/hda.hpp"
#include "x86-64/memory/memory.h"
#include "x86-64/memory/kmalloc.h"
#include "x86-64/memory/malloc.h"
#include "drivers/display/vga.h"
#include "drivers/pci/pci.h"


extern "C" int hda_probe(struct pcidev *p);
extern "C" bool hda_playback_active(void);
extern "C" bool hda_playback_start(const struct pcidev *device, u8 rate, void *pcm, u64 bytes);
extern "C" void release_playback(void);

static constexpr u16 vendor_ids[] = {0x8086}; // Intel

// Intel PCI controller IDs, including platforms handled by the HDA and DSP drivers.
static constexpr u16 device_ids[] = {
    0x02C8, 0x02C9, 0x06C8, 0x06C9, 0x0F04, 0x18D9, 0x1A98, 0x1C20,
    0x1D20, 0x1E20, 0x2284, 0x2668, 0x269A, 0x27D8, 0x284B, 0x293E,
    0x293F, 0x3198, 0x34C8, 0x38C8, 0x3A3E, 0x3A6E, 0x3B56, 0x3B57,
    0x3DC8, 0x43C8, 0x4B55, 0x4B58, 0x4D28, 0x4DC8, 0x51C8, 0x51C9,
    0x51CA, 0x51CB, 0x51CC, 0x51CD, 0x51CE, 0x51CF, 0x54C8, 0x5A98,
    0x6E50, 0x7728, 0x7A50, 0x7AD0, 0x7E28, 0x7F50, 0x811B, 0x8C20,
    0x8CA0, 0x8D20, 0x8D21, 0x9C20, 0x9C21, 0x9CA0, 0x9D70, 0x9D71,
    0x9DC8, 0xA0C8, 0xA170, 0xA171, 0xA1F0, 0xA270, 0xA2F0, 0xA348,
    0xA3F0, 0xA828, 0xD328, 0xE328, 0xE428, 0xF0C8, 0xF1C8,
};

static bool discovered = false;



void HDA_find_callback(const PCI_ret *device, void *context) {
    if (discovered || !device || !context)
        return;


    if (device->PCI_status != PCI_STATUS_SUCCESS)
        return;


    if (device->common.class_code != 0x04 ||
        (device->common.subclass != 0x03 && device->common.subclass != 0x01))
        return;

    if (device->vendor_id != vendor_ids[0])
        return;


    for (u16 device_id : device_ids) {
        if (device->device_id == device_id)
            goto matched;
    }

    return;

    matched:

        struct pcidev *dev = (struct pcidev *)context;
        dev->prog = device->common.prog_if;
        dev->cls = device->common.class_code;
        dev->sub = device->common.subclass;

        for (u8 i = 0; i < 6; i++) 
            dev->bar[i] = device->header.header0.bar[i]; // fill bars

        dev->device = device->device_id;
        dev->vendor = device->vendor_id;
        dev->rev = device->common.revision_id;
        dev->bus = device->Bus;
        dev->dev = device->Device;
        dev->fn = device->Function;

        dev->irq = device->header.header0.interrupt_line;

        discovered = true;
    
}



bool HDA::HDA_init(struct pcidev *p) {
    int res = hda_probe(p);
    if (res == 0)
        return true;
    else
        return false;
}




HDA::HDA() {
    found = false;
    memcpy(vendor, "HDA", 4);
    pci = true;


    pci_enumerate(HDA_find_callback, &device);
    addr = {
        .segment = 0,
        .bus = device.bus,
        .device = device.dev,
        .function = device.fn
    };

    if (!discovered) {
        printf("dem-SND: no HDA device found\n");
        return;
    }

    found = HDA_init(&device);
    
    if (!found)
        printf("HDA %u:%u.%u: failed to initialize\n", (unsigned int)device.bus, 
        (unsigned int)device.dev, (unsigned int)device.fn);
    else {
        printf("HDA %u:%u.%u: discovered and probed successfully\n", (unsigned int)device.bus,
        (unsigned int)device.dev, (unsigned int)device.fn);
    }

}



bool HDA::poll_stop(void) {
    return !hda_playback_active();
}

static void free_input_buffer(void *buffer) {
    if ((u64)buffer < 0xFFFF800000000000)
        free(buffer, false);
    else
        kfree(buffer);
}

void HDA::stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) {
    if (!buffer)
        return;

    if (!found || hda_playback_active() || (mode != BIT8 && mode != BIT16)) {
        free_input_buffer(buffer);
        return;
    }

    const u64 channels = stereo ? 2 : 1;
    const u64 frames = length / (channels * (mode == BIT16 ? 2 : 1));
    if (!frames || frames > (~0ULL / 4)) {
        free_input_buffer(buffer);
        return;
    }

    const u64 pcm_bytes = frames * 4;
    u16 *pcm = static_cast<u16 *>(kmalloc(pcm_bytes));
    if (!pcm) {
        free_input_buffer(buffer);
        return;
    }

    const u8 *src = static_cast<const u8 *>(buffer);
    if (mode == BIT8) {
        for (u64 i = 0; i < frames; i++) {
            const u8 *frame = src + i * channels;
            pcm[2 * i] = (frame[0] - 128) * 256;
            pcm[2 * i + 1] = (frame[channels - 1] - 128) * 256;
        }
    } else if (stereo) {
        memcpy(pcm, src, pcm_bytes);
    } else {
        for (u64 i = 0; i < frames; i++) {
            u16 sample = src[2 * i] | (src[2 * i + 1] << 8);
            pcm[2 * i] = sample;
            pcm[2 * i + 1] = sample;
        }
    }

    free_input_buffer(buffer);
    if (!hda_playback_start(&device, (u8)hz, pcm, pcm_bytes))
        kfree(pcm);
}

extern "C" void hda_set_vol(const struct pcidev *device, u32 amt);
extern "C" u32 hda_get_vol(const struct pcidev *device);

void HDA::set_volume(u32 amt) {
    if (amt > 100) amt = 100;

    hda_set_vol(&device, amt);
}


u32 HDA::get_vol(void) {
    return hda_get_vol(&device);
}



void HDA::stop_playback(void) {
    if (hda_playback_active())
        release_playback();
}