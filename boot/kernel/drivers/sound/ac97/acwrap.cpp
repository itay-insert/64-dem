#include "drivers/sound/ac97.hpp"
#include "drivers/pci/pci.h"
#include "x86-64/memory/memory.h"
#include "drivers/display/vga.h"
#include "x86-64/memory/kmalloc.h"
#include "x86-64/memory/malloc.h"

extern struct pcidev *dev;
bool ac97_en = false;

u16 vendor_ids[5] = {
    0x8086, // intel (nice! got the refrence)
    0x10DE, // Nividia
    0x1022, // AMD
    0x1039, // SIS
    0x1106, // VIA 
};

u16 *device_id_ptrs[5];


u8 device_id_counts[5] = {
    11, 9, 2, 1, 2
};


u16 intel_device_ids[11] = {
    0x2415, 0x2425, 0x2445, 0x2485, 0x24C5,
    0x24D5, 0x25A6, 0x266E, 0x27DE, 0x2698, 0x7195
};
 // supported device_ids for intel


u16 Nvidia_device_ids[9] = {
    0x01B1, 0x006A, 0x00DA, 0x00EA, 0x008A, 
    0x0059, 0x003A, 0x0068, 0x026B
};
 // supported device_ids for nvidia


u16 AMD_device_ids[2] = {
    0x7445, 0x746D
};

// supported device ids for AMD


u16 SIS_device_ids[1] = {
    0x7012
};

// supported device_ids for SIS

u16 VIA_device_ids[2] = {
    0x3058, 0x3059
};

// supported device_ids for VIA

static inline void init_device_ids_ptrs(void) {
    device_id_ptrs[0] = intel_device_ids;
    device_id_ptrs[1] = Nvidia_device_ids;
    device_id_ptrs[2] = AMD_device_ids;
    device_id_ptrs[3] = SIS_device_ids;
    device_id_ptrs[4] = VIA_device_ids;
}


bool discovered = false;

void ac97_find_callback(const PCI_ret *device, void *context) {
    if (!device || !context || discovered)
        return;

    if (device->PCI_status != PCI_STATUS_SUCCESS)
        return; // return if failure


    if (device->common.class_code != 0x04 || device->common.subclass != 0x01)
        return;  // return if unmatching class and subclass codes


    init_device_ids_ptrs();
    u16 *device_ids_ptr = nullptr;
    u8 count = 0;

    for (u8 i = 0; i < 5; i++) {
        if (device->vendor_id == vendor_ids[i]) {
            device_ids_ptr = device_id_ptrs[i];
            count = device_id_counts[i];
            goto resolve;
        }
    }

    exit:

        return;


    resolve:
    
        for (u8 i = 0; i < count; i++) {
            if (device->device_id == device_ids_ptr[i])
                goto matched;
        }

        goto exit;

    matched:

        struct pcidev *dev = (struct pcidev *)context;
        dev->prog = device->common.prog_if;
        dev->cls = 0x04;
        dev->sub = 0x01; // fill prog_if, class_code and subclass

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



AC97::AC97() {
    memcpy(vendor, "AC97", 5);
    found = false;
    pci = true;
    
    pci_enumerate(ac97_find_callback, &device);
    addr = {
        .segment = 0,
        .bus = device.bus,
        .device = device.dev,
        .function = device.fn
    };

    if (!discovered) {
        printf("dem-SND: no AC97 device found\n");
        return;
    }

    found = AC97_init(&device);
    ac97_en = found;
    
    if (!found)
        printf("AC97 %u:%u.%u: failed to initialize\n", (unsigned int)device.bus, 
        (unsigned int)device.dev, (unsigned int)device.fn);
    else {
        printf("AC97 %u:%u.%u: discovered and probed successfully\n", (unsigned int)device.bus,
        (unsigned int)device.dev, (unsigned int)device.fn);
        dev = &device;
    }
}



bool AC97::AC97_init(struct pcidev *p) {
    int res = ac97_probe(p);
    if (res < 0)
        return false;
    else if (res == 0)
        return true;


    return false;
}

constexpr int sample_rate_hz(SampleRate rate) {
    constexpr int rates[] = {8000, 11025, 16000, 22050, 32000, 44100, 48000};
    const auto index = static_cast<u8>(rate);

    if (index >= sizeof(rates) / sizeof(rates[0]))
        return 0;

    return rates[index];
}



void AC97::stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) {
    u64 pcm_bytes = length;
    void *new_buffer = kmalloc(length);
    memcpy(new_buffer, buffer, length);
    if ((u64)buffer < 0xFFFF800000000000)
        free(buffer, false);
    else
        kfree(buffer);

    buffer = new_buffer;

    if (mode == BIT8 && !stereo) {
        // convert 8-bit samples to 16-bit
        pcm_bytes = length * 4;
        new_buffer = kmalloc(pcm_bytes);
        u16 *f16 = (u16 *)new_buffer;
        u8 *f8 = (u8 *)buffer;

        for (u64 i = 0; i < length; i++) {
            f16[2*i] = (f8[i] - 128) * 256;
            f16[2*i+1] = (f8[i] - 128) * 256;
        }

        
        kfree(buffer);

        buffer = new_buffer;
    } else if (!stereo && mode == BIT16) {
        const u64 samples = length / sizeof(u16);
        pcm_bytes = samples * 4;
        new_buffer = kmalloc(pcm_bytes);
        u16 *f16 = (u16 *)new_buffer;
        u16 *of16 = (u16 *)buffer;

        for (u64 i = 0; i < samples; i++) {
            f16[2*i] = of16[i];
            f16[2*i+1] = of16[i];
        }

        kfree(buffer);
        buffer = new_buffer;
    } else if (stereo && mode == BIT8) {
        pcm_bytes = length * 2;
        new_buffer = kmalloc(pcm_bytes);
        u16 *f16 = (u16 *)new_buffer;
        u8 *f8 = (u8 *)buffer;

        for (u64 i = 0; i < length; i++) 
            f16[i] = (f8[i] - 128) * 256;

        kfree(buffer);
        buffer = new_buffer;
    }


    stream_wrapper(sample_rate_hz(hz), buffer, pcm_bytes);
    return;
}

extern bool streaming;

bool AC97::poll_stop(void) {
    if (!streaming)
        return true;
    else
        return false;
}


extern "C" void ac97_set_vol(u32 amt);
extern "C" u32 ac97_read_master(void);

void AC97::set_volume(u32 amt) {
    if (amt > 100)
        amt = 100;

    ac97_set_vol(amt);
}



u32 AC97::get_vol(void) {
    return ac97_read_master();
}


void AC97::stop_playback(void) {
    streaming = false;
}