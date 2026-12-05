#include "drivers/sound/hda.hpp"
#include "x86-64/memory/memory.h"
#include "x86-64/memory/kmalloc.h"
#include "x86-64/memory/malloc.h"
#include "drivers/display/vga.h"
#include "drivers/pci/pci.h"


extern "C" int hda_probe(struct pcidev *p);
extern "C" void hda_remove(u32 bdf);
extern "C" bool hda_playback_active(void);
extern "C" bool hda_playback_start(const struct pcidev *device, u8 rate, void *pcm, u64 bytes);
extern "C" void release_playback(void);

// Intel PCI controller IDs, including platforms handled by the HDA and DSP drivers.
static constexpr u16 intel_device_ids[] = {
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

static constexpr u16 amd_device_ids[] = {
    0x1308, 0x1314, 0x13EA, 0x1457, 0x1487, 0x157A, 0x157E, 0x15DE,
    0x15E3, 0x1637, 0x780D,
};

static constexpr u16 ati_device_ids[] = {
    0x0002, 0x1308, 0x1314, 0x13EA, 0x157A, 0x15B3, 0x15DE, 0x1637,
    0x1640, 0x1714, 0x437B, 0x4383, 0x7919, 0x793B, 0x960F, 0x970F,
    0x9840, 0x9902, 0x9921, 0xAA00, 0xAA08, 0xAA10, 0xAA18, 0xAA20,
    0xAA28, 0xAA30, 0xAA38, 0xAA40, 0xAA48, 0xAA50, 0xAA58, 0xAA60,
    0xAA68, 0xAA80, 0xAA88, 0xAA90, 0xAA98, 0xAAA0, 0xAAA8, 0xAAB0,
    0xAAB8, 0xAAC0, 0xAAC8, 0xAAD8, 0xAAE0, 0xAAE8, 0xAAF0, 0xAAF8,
    0xAB00, 0xAB08, 0xAB10, 0xAB18, 0xAB20, 0xAB28, 0xAB30, 0xAB38,
    0xAB40,
};

static constexpr u16 nvidia_device_ids[] = {
    0x0094, 0x026C, 0x0371, 0x03E4, 0x03F0, 0x044A, 0x044B, 0x055C,
    0x055D, 0x0774, 0x0775, 0x0776, 0x0777, 0x07FC, 0x07FD, 0x0AC0,
    0x0AC1, 0x0AC2, 0x0AC3, 0x0BE2, 0x0BE3, 0x0BE4, 0x0BE5, 0x0BE9,
    0x0BEA, 0x0BEB, 0x0BEE, 0x0D94, 0x0D95, 0x0D96, 0x0D97, 0x0E08,
    0x0E09, 0x0E0A, 0x0E0B, 0x0E0C, 0x0E0F, 0x0E1A, 0x0E1B, 0x0FB0,
    0x0FB8, 0x0FB9, 0x0FBA, 0x0FBB, 0x0FBC, 0x10EF, 0x10F0, 0x10F1,
    0x10F7, 0x10F8, 0x10F9, 0x10FA, 0x1AEB, 0x1AEF, 0x228B, 0x228E,
    0x2291, 0x22BA, 0x22BB, 0x22BC, 0x22BD, 0x22BE, 0x22E8, 0x22E9,
    0x22EB, 0x22EC, 0x2F80,
};

static constexpr u16 sis_device_ids[] = {0x7502};
static constexpr u16 via_device_ids[] = {0x3288, 0x9140, 0x9170};

static constexpr struct {
    u16 vendor_id;
    const u16 *device_ids;
    u64 device_count;
} hda_pci_ids[] = {
    {0x8086, intel_device_ids, sizeof(intel_device_ids) / sizeof(u16)},
    {0x1022, amd_device_ids, sizeof(amd_device_ids) / sizeof(u16)},
    {0x1002, ati_device_ids, sizeof(ati_device_ids) / sizeof(u16)},
    {0x10DE, nvidia_device_ids, sizeof(nvidia_device_ids) / sizeof(u16)},
    {0x1039, sis_device_ids, sizeof(sis_device_ids) / sizeof(u16)},
    {0x1106, via_device_ids, sizeof(via_device_ids) / sizeof(u16)},
};

static bool hda_pci_match(u16 vendor_id, u16 device_id) {
    for (const auto &vendor : hda_pci_ids) {
        if (vendor.vendor_id != vendor_id)
            continue;

        for (u64 i = 0; i < vendor.device_count; i++) {
            if (vendor.device_ids[i] == device_id)
                return true;
        }
        return false;
    }
    return false;
}

void HDA::HDA_find_callback(const PCI_ret *device, void *context) {
    if (!device || !context || device->PCI_status != PCI_STATUS_SUCCESS)
        return;

    HDA *hda = static_cast<HDA *>(context);
    if (hda->found || device->common.class_code != 0x04 ||
        (device->common.subclass != 0x03 && device->common.subclass != 0x01) ||
        !hda_pci_match(device->vendor_id, device->device_id))
        return;

    struct pcidev *dev = &hda->device;
    dev->prog = device->common.prog_if;
    dev->cls = device->common.class_code;
    dev->sub = device->common.subclass;

    for (u8 i = 0; i < 6; i++)
        dev->bar[i] = device->header.header0.bar[i];

    dev->device = device->device_id;
    dev->vendor = device->vendor_id;
    dev->rev = device->common.revision_id;
    dev->bus = device->Bus;
    dev->dev = device->Device;
    dev->fn = device->Function;
    dev->irq = device->header.header0.interrupt_line;

    if (hda_probe(dev) != 0) {
        hda_remove(PCI_BDF(dev));
        printf("HDA %u:%u.%u: failed to initialize\n", (unsigned int)dev->bus,
               (unsigned int)dev->dev, (unsigned int)dev->fn);
        return;
    }

    hda->found = true;
}

HDA::HDA() : device{} {
    found = false;
    memcpy(vendor, "HDA", 4);
    pci = true;
    addr = {};

    pci_enumerate(HDA_find_callback, this);
    if (!found) {
        if (!device.vendor)
            printf("dem-SND: no HDA device found\n");
        return;
    }

    addr = {
        .segment = 0,
        .bus = device.bus,
        .device = device.dev,
        .function = device.fn
    };

    printf("HDA %u:%u.%u: discovered and probed successfully\n", (unsigned int)device.bus,
           (unsigned int)device.dev, (unsigned int)device.fn);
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
