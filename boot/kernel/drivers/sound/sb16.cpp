#include "drivers/sound/sb16.hpp"
#include "drivers/timers/timer.hpp"
#include "drivers/pci/pci.h"
#include "drivers/display/vga.h"
#include "x86-64/memory/memory.h"
#include "x86-64/memory/kmalloc.h"
#include "x86-64/memory/pagepool.h"
#include "x86-64/ports.h"
#include "x86-64/io.h"
#include "x86-64/idt.h"
#include "x86-64/apic.h"
#include "x86-64/lowlevel.h"
#include "x86-64/memory/malloc.h"
#include "x86-64/memory/kmalloc.h"
#include "x86-64/paging.h"


#define DSP_MIXER 0
#define DSP_MIXER_DATA 1
#define DSP_RESET 2
#define DSP_READ 6
#define DSP_WRITE 8
#define DSP_READ_STATUS 10
#define DSP_IA 11


#define SB_CTL 0
#define SB_STATUS 4
#define MEM_PAGE 0x0C
#define RATE_CONVERTOR 0x10
#define AC97 0x14
#define LEGACY 0x18
#define SERIAL 0x20
#define DAC1 0x24
#define DAC2_COUNT 0x28
#define ADC 0x2C

#define DAC2_FRAME 0x38
#define DAC2_SIZE 0x3C

extern "C" u64 get_irq_addr(void);
extern u64 dma_addr;

u16 io_base = 0x224;
u64 buffer_size = 0;

bool streaming = false;

void *dma = nullptr;
void *stream_buff = nullptr;
u64 buffer_index = 0;

u64 cycles = 0;

u16 E_version = 0x1371;
pci_address_t addr = {0};


static inline bool sb16_reset_dsp(void) {
    outb(0x224+DSP_RESET, 1); // send 1 to the dsp reset port
    
    sleep_ms(3); // wait 3 microseconds
    
    outb(0x224+DSP_RESET, 0); // send 0 to the dsp reset port
    
    if (inb(0x224+DSP_READ) == 0xAA) 
        return true;
    else {
        outb(0x244+DSP_RESET, 1); // check other base (0x240)

        sleep_ms(3);

        outb(0x244+DSP_RESET, 0);

        if (inb(0x244+DSP_READ) == 0xAA) {
            io_base = 0x244;
            return true;
        } else    
            return false;
    }
}


static inline void sb16_irq_set(u8 irq) {
    outb(io_base+DSP_MIXER, 0x80);
    outb(io_base+DSP_MIXER_DATA, 0x04);
}


void sb16_find_callback(const PCI_ret *device, void *context) {
    sb16 *dev = (sb16 *)context;

    if (dev->found || !device || !context)
        return;

    dev->io_base = 0;
    dev->found = false;
    dev->legacy = true;
    // initialize dev

    if (device->PCI_status != PCI_STATUS_SUCCESS)
        return;

    if (device->common.class_code != 0x04 || device->common.subclass != 0x01)
        return;


    if (device->vendor_id != 0x1274 || device->device_id != E_version)
        return;



    pci_address_t address = {
        .segment = device->Segment,
        .bus = device->Bus,
        .device = device->Device,
        .function = device->Function
    };

    pci_bar_t bar0; 
    if (pci_read_bar(address, 0, 0, &bar0) !=  PCI_STATUS_SUCCESS)
        return;

    dev->found = true;
    dev->io_base = bar0.address;
    dev->legacy = false;
    pci_set_command_bits(address, PCI_COMMAND_IO_SPACE | PCI_COMMAND_BUS_MASTER, 0); // enable bus mastering and space i/o for pci sb16
    addr = address;
}





bool SB16::sb16_init(sb16 *dev) {
    if (!sb16_reset_dsp()) {
        E_version = 0x1371;
        if (pci_enumerate(sb16_find_callback, dev) != PCI_STATUS_SUCCESS) 
            return false;

        if (dev->found == false) {
            E_version = 0x5000;
            if (pci_enumerate(sb16_find_callback, dev) != PCI_STATUS_SUCCESS) 
                return false;
        }
        return dev->found;
    } else {
        dev->legacy = true;
        dev->io_base = io_base;
        dev->found = true;
        return true;
    }
}

dma_ret sb16_dma = {0};

bool sb16_legacy_init(void) {
    outb(io_base+DSP_WRITE, 1); // turn speaker on

    buffer_size = 0xFFFF;
    sb16_dma.physical_address = 0x80000; // allocate 64kb of dma
    sb16_dma.SizeInPages = 0xFF;
    sb16_dma.status = 0;
    sb16_dma.virtual_address = sb16_dma.physical_address;
    create_mapping(sb16_dma.physical_address, sb16_dma.physical_address, 0xFF, 0x03, KernelPML4);

    memset((void *)sb16_dma.physical_address, 0, 0xFFFF);

    if (sb16_dma.physical_address & ~0xFFFFFF) // make sure allocation stays within 24-bit range
        return false;

    dma_addr = sb16_dma.virtual_address;

    outb(io_base+DSP_WRITE, 0xD1); // turn speaker on

    sb16_irq_set(0x04); // set irq7
    idt_set_gate(0x27, get_irq_addr(), 0, INTERRUPT_GATE);
    idt_reload(); // install sb16 interrupt handler on irq7

    u32 irq7_redirection = 0x10 + 2 * 7;
    u32 vector = 0x27;
    u32 masked = 1u << 16;
    u32 destination = lapic_read(0x20) & 0xFF000000u;

    ioapic_write_register(irq7_redirection, vector | masked);
    ioapic_write_register(irq7_redirection + 1, destination);
    ioapic_write_register(irq7_redirection, vector);
    

    outb(0x0A, 5); // disable channel 1
    outb(0x0C, 1); // flip-flop
    outb(0x0B, 0x49); // transfer mode


    u32 addr = (u32)sb16_dma.physical_address;
    u8 high = (u8)(addr >> 16);
    u8 mid = (u8)(addr >> 8);
    u8 low = (u8)addr;

    outb(0x83, high); // high byte of 24-bit dma address
    outb(0x02, low); // low byte of 24-bit dma address
    outb(0x02, mid); // mid byte of 24-bit dma address

    outb(0x03, 0xFF); // count low = 0xFF
    outb(0x03, 0xFF); // count high = 0xFF
    outb(0x0A, 1); // enable channel 1

    // legacy sb16 is ready for streaming!
    return true;
}


#define ES_SYNC_RES (1 << 14)
#define ES_DAC2_EN (1 << 5)

static bool es1371_src_write(u16 base, u8 address, u16 value) {
    constexpr u32 busy = 1u << 23;
    constexpr u32 write_enable = 1u << 24;
    constexpr u32 control_mask = 0xFu << 19;

    for (unsigned attempt = 0; attempt < 10000; ++attempt) {
        const u32 state = inl(base + RATE_CONVERTOR);
        if ((state & busy) == 0) {
            outl(base + RATE_CONVERTOR,
                 (state & control_mask) | ((address & 0x7Fu) << 25) |
                 write_enable | value);
            return true;
        }
    }
    return false;
}


static bool es1371_codec_access(u16 base, u8 reg, u16 &value) {
    constexpr u32 codec_busy = 1u << 30;
    constexpr u32 codec_ready = 1u << 31;
    constexpr u32 src_busy = 1u << 23;
    constexpr u32 src_window = 1u << 16;
    constexpr u32 src_state_mask = 0x00870000u;

    const u16 codec = base + AC97;
    const u16 src = base + RATE_CONVERTOR;
    u32 status = 0;

    const auto wait_bits = [&status](u16 port, u32 mask, u32 expected) {
        for (unsigned attempt = 0; attempt < 10000; ++attempt) {
            status = inl(port);
            if ((status & mask) == expected)
                return true;
        }
        return false;
    };

    if (!wait_bits(codec, codec_busy, 0) || !wait_bits(src, src_busy, 0))
        return false;

    constexpr u32 src_controls = 0xFu << 19;
    const u32 saved_src = status & ((0x7Fu << 25) | src_controls);
    outl(src, (saved_src & src_controls) | src_window);

    const bool can_issue = wait_bits(src, src_state_mask, 0) &&
                           wait_bits(src, src_state_mask, src_window);
    if (can_issue)
        outl(codec, (1u << 23) | ((reg & 0x7Fu) << 16));

    if (!wait_bits(src, src_busy, 0))
        return false;
    outl(src, saved_src);

    if (!can_issue || !wait_bits(codec, codec_busy | codec_ready, codec_ready))
        return false;

    value = static_cast<u16>(status);
    return true;
}


bool sb16_pci_init_e1371(sb16 *dev) {
    if (dev->legacy || !dev->found)
        return false;

    u16 io_base = dev->io_base;

    // reset pci sb16

    outl(io_base+SB_CTL, 0); // disable all channels
    
    outl(io_base+SERIAL, 0); // disable serial interrupts

    outl(io_base+LEGACY, 0); // disable legacy event capture

    outl(io_base+SB_CTL, ES_SYNC_RES); // generate ac'97 warm reset

    sleep_ms(2); // wait two mileseconds for reset

    outl(io_base+SB_CTL, 0); // release reset

    const auto wait_src_idle = [io_base]() {
        for (unsigned attempt = 0; attempt < 10000; ++attempt) {
            if ((inl(io_base + RATE_CONVERTOR) & (1u << 23)) == 0)
                return true;
        }
        return false;
    };

    if (!wait_src_idle())
        return false;
    outl(io_base + RATE_CONVERTOR, 1u << 22); // Disable SRC during setup.

    for (unsigned address = 0; address < 0x80; ++address) {
        if (!es1371_src_write(io_base, static_cast<u8>(address), 0))
            return false;
    }

    constexpr u8 channels[] = {0x70, 0x74, 0x78}; // DAC1, DAC2, ADC
    for (u8 channel : channels) {
        if (!es1371_src_write(io_base, channel,     0x0100) ||
            !es1371_src_write(io_base, channel + 1, 0x4000))
            return false;
    }

    constexpr u8 gains[] = {0x6C, 0x6D, 0x7C, 0x7D, 0x7E, 0x7F};
    for (u8 address : gains) {
        if (!es1371_src_write(io_base, address, 0x1000))
            return false;
    }

    if (!wait_src_idle())
        return false;
    outl(io_base + RATE_CONVERTOR, 0); // Enable SRC after the last write.
    if (!wait_src_idle())
        return false;


    buffer_size = 256000;
    sb16_dma = allocate_dma(256000); // allocate 256kb of dma for sb16
    
    if (sb16_dma.physical_address & ~0xFFFFFFFF) //  make sure the allocation stays withing the 32-bit range
        return false;

    u32 phys = (u32)sb16_dma.physical_address;
    dma_addr = sb16_dma.virtual_address;


    u32 ctrl = inl(io_base+SB_CTL);

    ctrl &= ~ES_DAC2_EN;
    outl(io_base+SB_CTL, ctrl);

    outl(io_base+MEM_PAGE, 0x0C); // enable MEM_PAGE (i think)
    
    outl(io_base+DAC2_FRAME, phys); // setup the dma physical address in the dac2_frame register

    outl(io_base+DAC2_SIZE, (buffer_size >> 2) - 1); // set up size in DWORDs


   
    return true;
}



static bool es1370_codec_write(u16 base, u8 reg, u8 value) {
    for (int attempt = 0; attempt < 100; ++attempt) {
        if ((inl(base + SB_STATUS) & (1u << 10)) == 0) {
            outw(base + 0x10, (static_cast<u16>(reg) << 8) | value);
            return true;
        }
        sleep_ms(1);
    }
    return false;
}



bool sb16_pci_init_e1370(sb16 *dev) {
    if (dev->legacy || !dev->found)
        return false;

    u16 io_base = dev->io_base;

    outl(io_base + SERIAL, 0);
    outl(io_base + SB_CTL, (30u << 16) | (1u << 1));

    if (!es1370_codec_write(io_base, 0x16, 0x03))
        return false;
    sleep_ms(1);

    if (!es1370_codec_write(io_base, 0x17, 0x00) || // Codec clock
        !es1370_codec_write(io_base, 0x10, 0x00) || // Clear other output routes
        !es1370_codec_write(io_base, 0x11, 0x0C) || // Route DAC2 to L/R
        !es1370_codec_write(io_base, 0x00, 0x08) || // Master left
        !es1370_codec_write(io_base, 0x01, 0x08) || // Master right
        !es1370_codec_write(io_base, 0x02, 0x08) || // PCM left
        !es1370_codec_write(io_base, 0x03, 0x08))   // PCM right
        return false;

    
    buffer_size = 256000;
    sb16_dma = allocate_dma(256000); // allocate 256kb of dma for sb16
    
    if (sb16_dma.physical_address & ~0xFFFFFFFF) //  make sure the allocation stays withing the 32-bit range
        return false;

    u32 phys = (u32)sb16_dma.physical_address;
    dma_addr = sb16_dma.virtual_address;


    
}




SB16::SB16() {
    memcpy(vendor, "SB16", 5);
    found = sb16_init(&device);
    addr = {0};

    if (device.legacy) {
        pci = false;
        if (!sb16_legacy_init()) {
            found = false;
            printf("SB16: legacy soundblaster init failed\n");
        }

    } else if (!device.legacy) {
        if (!sb16_pci_init_e1371(&device)) {
            found = false;
            printf("SB16: PCI soundblaster init failed\n");
        }
    }
}

constexpr int sample_rate_hz(SampleRate rate) {
    constexpr int rates[] = {8000, 11025, 16000, 22050, 32000, 44100, 48000};
    const auto index = static_cast<u8>(rate);

    if (index >= sizeof(rates) / sizeof(rates[0]))
        return 0;

    return rates[index];
}

bool sb16_time_constant(int rate, bool stereo, u8 &argument) {
    if (rate < 5000 || rate > 44100)
        return false;

    const u32 transfer_rate = static_cast<u32>(rate) * (stereo ? 2u : 1u);
    const u32 time_constant = 65536u - 256'000'000u / transfer_rate;
    argument = static_cast<u8>(time_constant >> 8);
    return true;
}

int rate = 0;
u8 current_mode = 0;
bool current_stereo = false;
u64 remaining_length = 0;
u64 bytes_copied = 0;

void legacy_sb16_stream(void) {
    if (cycles == 0)
        return;

   if (rate > 44100)
        rate = 44100; // adjust rate
        
    u8 time_constant = 0;
    sb16_time_constant(rate, current_stereo, time_constant);
    
    // convert hz to sb16 time constant

    u64 address = sb16_dma.physical_address;
    u16 count = (current_mode == BIT16) ? ((bytes_copied >> 1) - 1) : (bytes_copied - 1);

    if (current_mode == BIT8) {
        outb(0x0A, 0x05); // Mask DMA channel 1
        outb(0x0B, 0x49); // Single transfer, memory to device
        outb(0x0C, 0);    // Reset the byte flip-flop
        outb(0x02, static_cast<u8>(address));
        outb(0x02, static_cast<u8>(address >> 8));
        outb(0x83, static_cast<u8>(address >> 16));
        outb(0x0C, 0);
        outb(0x03, static_cast<u8>(count));
        outb(0x03, static_cast<u8>(count >> 8));
        outb(0x0A, 0x01); // Unmask DMA channel 1
    } else {
        outb(0xD4, 0x05); // Mask DMA channel 5
        outb(0xD6, 0x49); // Single transfer, memory to device
        outb(0xD8, 0);    // Reset DMA byte flip-flop

        u64 word_address = address >> 1;

        outb(0xC4, static_cast<u8>(word_address));
        outb(0xC4, static_cast<u8>(word_address >> 8));
        outb(0x8B, static_cast<u8>((address >> 16) & 0xFE));
        outb(0xD8, 0);
        outb(0xC6, static_cast<u8>(count));
        outb(0xC6, static_cast<u8>(count >> 8));
        outb(0xD4, 0x01); // Unmask DMA channel 
    }

    outb(io_base+DSP_WRITE, 0x40); // set time constant
    outb(io_base+DSP_WRITE, time_constant);

    u8 mode = (current_mode) ? 0xB0 : 0xC0;

    outb(io_base+DSP_WRITE, mode); // set up mode

    u8 out = current_stereo ? 0x30 : 0x00;
    outb(io_base+DSP_WRITE, out);

    outb(io_base+DSP_WRITE, (u8)count); // count low byte
    outb(io_base+DSP_WRITE, (u8)(count >> 8)); // count high byte

    cycles--;
}

static void sb16_acknowledge_irq(void) {
    inb(io_base + (current_mode == BIT8 ? DSP_READ_STATUS : DSP_IA));
}

static void sb16_finish_stream(void) {
    cycles = 0;
    buffer_index = 0;
    kfree(stream_buff);
    stream_buff = nullptr;
    streaming = false;
}

extern "C" void SB_handler(void) {
    outb(io_base + DSP_MIXER, 0x82);
    const u8 irq_source = current_mode == BIT8 ? 0x01 : 0x02;
    if (!(inb(io_base + DSP_MIXER_DATA) & irq_source))
        return;
    sb16_acknowledge_irq();

    if (!streaming)
        return;
    if (cycles == 0) {
        sb16_finish_stream();
        return;
    }

    memcpy(dma, stream_buff+buffer_index, (remaining_length < buffer_size) ? (remaining_length % buffer_size) : buffer_size);
    bytes_copied = (remaining_length < buffer_size) ? (remaining_length % buffer_size) : buffer_size;
    buffer_index += (remaining_length < buffer_size) ? (remaining_length % buffer_size) : buffer_size;
    remaining_length -= (remaining_length < buffer_size) ? (remaining_length % buffer_size) : buffer_size;

    legacy_sb16_stream();
}


void SB16::stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) {
    if (streaming || !found)
        return;

    dma = (void *)sb16_dma.virtual_address;
    void *new_buffer = kmalloc(length);
    memcpy(new_buffer, buffer, length);
    if ((u64)buffer < 0xFFFF800000000000)
        free(buffer, false);
    else
        kfree(buffer);

    buffer = new_buffer;

    if (mode == BIT8)
        buffer_size = 0xFFFF;
    else 
        buffer_size = 0xFFFC;

    stream_buff = buffer;
    memcpy(dma, buffer, (length < buffer_size) ? (length % buffer_size) : buffer_size);
    bytes_copied = (length < buffer_size) ? (length % buffer_size) : buffer_size;
    buffer_index += (length < buffer_size) ? (length % buffer_size) : buffer_size;
    streaming = true;
    remaining_length = length - ((length < buffer_size) ? (length % buffer_size) : buffer_size);

    rate = sample_rate_hz(hz);
    current_mode = mode;
    current_stereo = stereo;

    cycles = (length + (buffer_size-1)) / buffer_size;
    if (device.legacy) {
        legacy_sb16_stream();
    } 
}



bool SB16::poll_stop(void) {
    if (!streaming)
        return true;
    else
        return false;
}


#define MIXER_VOL 0x22


static inline void set_sb16_master_vol(u8 left, u8 right) {
    if (left > 15) left = 15;
    if (right > 15) right = 15;

    outb(io_base+DSP_MIXER, MIXER_VOL);
    outb(io_base+DSP_MIXER_DATA, (left << 4) | right);
}

void SB16::set_volume(u32 amt) {
    if (!device.legacy)
        return;

    if (amt > 100) amt = 100;

    u8 val = (u8)((amt * 15 + 50) / 100);

    set_sb16_master_vol(val, val);
}




u32 SB16::get_vol(void) {
    if (!device.legacy)
        return 0;

    outb(io_base+DSP_MIXER, MIXER_VOL);
    const u8 volume = inb(io_base + DSP_MIXER_DATA);
    const u32 channel_sum = (volume >> 4) + (volume & 0x0F);
    return (channel_sum * 100 + 15) / 30;
}



void SB16::stop_playback(void) {
    if (!streaming)
        return;
    if (!device.legacy) {
        cycles = 0;
        return;
    }

    const bool bit8 = current_mode == BIT8;
    outb(io_base + DSP_WRITE, bit8 ? 0xD0 : 0xD5); // Pause the DSP's DMA transfer.
    outb(bit8 ? 0x0A : 0xD4, 0x05); // Mask DMA channel 1 or 5.
    sb16_acknowledge_irq();
    sb16_finish_stream();
}
