#include "drivers/sound/sb16.hpp"
#include "drivers/sound/pcm.h"
#include "drivers/timers/timer.hpp"
#include "drivers/display/vga.h"
#include "x86-64/memory/memory.h"
#include "x86-64/memory/kmalloc.h"
#include "x86-64/ports.h"
#include "x86-64/idt.h"
#include "x86-64/apic.h"
#include "x86-64/lowlevel.h"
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
extern "C" u64 lock_irqs(void);
extern "C" void unlock_irqs(u64 flags);

static constexpr u64 ISA_DMA_ADDRESS = 0x80000;
static constexpr u32 ISA_DMA_BYTES = 0x10000;
static constexpr u16 SB16_MAX_RATE = 44100;
static u16 io_base;

static bool sb16_write(u16 base, u8 value) {
    for (unsigned attempt = 0; attempt < 1000; ++attempt) {
        if (!(inb(base + DSP_WRITE) & 0x80)) {
            outb(base + DSP_WRITE, value);
            return true;
        }
    }
    return false;
}

static bool sb16_read(u16 base, u8 &value) {
    for (unsigned attempt = 0; attempt < 1000; ++attempt) {
        if (inb(base + DSP_READ_STATUS) & 0x80) {
            value = inb(base + DSP_READ);
            return true;
        }
    }
    return false;
}

static bool sb16_probe(u16 base) {
    outb(base + DSP_RESET, 1);
    udelay(3);
    outb(base + DSP_RESET, 0);

    u8 reply, major, minor;
    return sb16_read(base, reply) && reply == 0xAA &&
           sb16_write(base, 0xE1) && sb16_read(base, major) && sb16_read(base, minor) &&
           major >= 4;
}

static void sb16_mixer_write(u8 reg, u8 value) {
    outb(io_base + DSP_MIXER, reg);
    outb(io_base + DSP_MIXER_DATA, value);
}

static u8 sb16_mixer_read(u8 reg) {
    outb(io_base + DSP_MIXER, reg);
    return inb(io_base + DSP_MIXER_DATA);
}

static bool sb16_legacy_init(void) {
    if (!sb16_write(io_base, 0xD1))
        return false;

    create_mapping(ISA_DMA_ADDRESS, ISA_DMA_ADDRESS, ISA_DMA_BYTES / 4096, 0x03, KernelPML4);
    flush_pages(ISA_DMA_ADDRESS, ISA_DMA_BYTES / 4096);

    sb16_mixer_write(0x80, 0x04); // IRQ 7
    sb16_mixer_write(0x81, 0x22); // DMA channels 1 and 5
    idt_set_gate(0x27, get_irq_addr(), 0, INTERRUPT_GATE);
    idt_reload();

    const u32 redirection = 0x10 + 2 * 7;
    const u32 vector = 0x27;
    ioapic_write_register(redirection, vector | (1u << 16));
    ioapic_write_register(redirection + 1, lapic_read(0x20) & 0xFF000000u);
    ioapic_write_register(redirection, vector);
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


    constexpr u32 buffer_size = 256000;
    const dma_ret sb16_dma = allocate_dma(buffer_size);
    if (sb16_dma.status)
        return false;
    if (sb16_dma.physical_address > UINT32_MAX - (buffer_size - 1)) {
        free_dma(sb16_dma.virtual_address);
        return false;
    }

    u32 phys = static_cast<u32>(sb16_dma.physical_address);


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

    
    return true;
}

SB16::SB16() {
    memcpy(vendor, "SB16", 5);
    pci = false;
    addr = {};
    found = false;

    // AudioPCI needs its own playback engine. Only expose the ISA DSP here.
    constexpr u16 bases[] = {0x224, 0x244};
    for (u16 base : bases) {
        if (sb16_probe(base)) {
            io_base = base;
            found = sb16_legacy_init();
            if (!found)
                printf("SB16: legacy Sound Blaster initialization failed\n");
            break;
        }
    }
}

static struct {
    void *buffer;
    struct pcm_source pcm;
    u64 length;
    u64 offset;
    u8 mode;
    bool stereo;
    bool active;
} playback;

static void sb16_program_dma(u16 count, bool bit16) {
    const u16 mask = bit16 ? 0xD4 : 0x0A;
    const u16 mode = bit16 ? 0xD6 : 0x0B;
    const u16 flip_flop = bit16 ? 0xD8 : 0x0C;
    const u16 address = bit16 ? 0xC4 : 0x02;
    const u16 count_port = bit16 ? 0xC6 : 0x03;
    const u16 page = bit16 ? 0x8B : 0x83;
    const u32 dma_address = bit16 ? ISA_DMA_ADDRESS / 2 : ISA_DMA_ADDRESS;

    outb(mask, 0x05);
    outb(mode, 0x49); // Single transfer, memory to device.
    outb(flip_flop, 0);
    outb(address, static_cast<u8>(dma_address));
    outb(address, static_cast<u8>(dma_address >> 8));
    outb(page, static_cast<u8>(ISA_DMA_ADDRESS >> 16));
    outb(flip_flop, 0);
    outb(count_port, static_cast<u8>(count));
    outb(count_port, static_cast<u8>(count >> 8));
    outb(mask, 0x01);
}

static bool sb16_play_block(void) {
    const u64 remaining = playback.length - playback.offset;
    const u32 bytes = remaining < ISA_DMA_BYTES ? static_cast<u32>(remaining) : ISA_DMA_BYTES;
    void *dma = reinterpret_cast<void *>(ISA_DMA_ADDRESS);
    if (playback.pcm.samples)
        pcm_read(&playback.pcm, dma, playback.offset, bytes);
    else
        memcpy(dma, static_cast<const u8 *>(playback.buffer) + playback.offset, bytes);

    const bool bit16 = playback.mode == BIT16;
    const u16 count = (bit16 ? bytes / 2 : bytes) - 1;
    const u8 format = (playback.stereo ? 0x20 : 0) | (bit16 ? 0x10 : 0);
    sb16_program_dma(count, bit16);
    if (!sb16_write(io_base, bit16 ? 0xB0 : 0xC0) ||
        !sb16_write(io_base, format) ||
        !sb16_write(io_base, static_cast<u8>(count)) ||
        !sb16_write(io_base, static_cast<u8>(count >> 8))) {
        outb(bit16 ? 0xD4 : 0x0A, 0x05);
        return false;
    }
    playback.offset += bytes;
    return true;
}

extern "C" void sb16_reap_playback(void) {
    if (!playback.active && playback.buffer) {
        void *buffer = playback.buffer;
        playback = {};
        kfree(buffer);
    }
}

extern "C" void SB_handler(void) {
    const u8 sources = sb16_mixer_read(0x82);
    if (sources & 0x01) inb(io_base + DSP_READ_STATUS);
    if (sources & 0x02) inb(io_base + DSP_IA);
    const u8 active_source = playback.mode == BIT16 ? 0x02 : 0x01;
    if (playback.active && (sources & active_source)) {
        if (playback.offset == playback.length || !sb16_play_block())
            playback.active = false;
    }
}

void SB16::stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) {
    const u32 source_rate = sample_rate_hz(hz);
    struct pcm_source pcm = {};
    void *samples;
    if (source_rate > SB16_MAX_RATE) {
        u64 stereo_bytes = 0;
        i16 *stereo_pcm = copy_stereo_pcm(mode, stereo, buffer, length, stereo_bytes);
        if (!stereo_pcm) return;
        if (!pcm_source_init(&pcm, stereo_pcm, stereo_bytes, source_rate, SB16_MAX_RATE)) {
            kfree(stereo_pcm);
            return;
        }
        samples = stereo_pcm;
        mode = BIT16;
        stereo = true;
        length = pcm.bytes;
    } else {
        samples = kmalloc(length);
        if (samples) memcpy(samples, buffer, length);
        free_sound_buffer(buffer);
        if (!samples) return;
    }

    const u64 flags = lock_irqs();
    sb16_reap_playback();
    if (playback.active) {
        kfree(samples);
    } else {
        playback.buffer = samples;
        playback.pcm = pcm;
        playback.length = length;
        const u16 rate = pcm.samples ? SB16_MAX_RATE : source_rate;
        playback.mode = mode;
        playback.stereo = stereo;

        // DSP 4.x takes the frame rate directly, including for stereo.
        playback.active = sb16_write(io_base, 0xD1) && sb16_write(io_base, 0x41) &&
                          sb16_write(io_base, static_cast<u8>(rate >> 8)) &&
                          sb16_write(io_base, static_cast<u8>(rate)) &&
                          sb16_play_block();
        sb16_reap_playback();
    }
    unlock_irqs(flags);
}

bool SB16::poll_stop(void) {
    return !playback.active;
}

#define MIXER_VOL 0x22

void SB16::set_volume(u32 amt) {
    if (amt > 100) amt = 100;
    const u8 level = (amt * 15 + 50) / 100;
    const u64 flags = lock_irqs();
    sb16_mixer_write(MIXER_VOL, (level << 4) | level);
    unlock_irqs(flags);
}

u32 SB16::get_vol(void) {
    const u64 flags = lock_irqs();
    const u8 volume = sb16_mixer_read(MIXER_VOL);
    unlock_irqs(flags);
    const u32 channel_sum = (volume >> 4) + (volume & 0x0F);
    return (channel_sum * 100 + 15) / 30;
}

void SB16::stop_playback(void) {
    const u64 flags = lock_irqs();
    if (playback.active) {
        const bool bit16 = playback.mode == BIT16;
        outb(bit16 ? 0xD4 : 0x0A, 0x05);
        sb16_write(io_base, bit16 ? 0xD5 : 0xD0);
        inb(io_base + (bit16 ? DSP_IA : DSP_READ_STATUS));
        playback.active = false;
    }
    sb16_reap_playback();
    unlock_irqs(flags);
}
