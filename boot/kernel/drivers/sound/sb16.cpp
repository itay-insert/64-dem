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


    if (device->vendor_id != 0x1274 || device->device_id != 0x1371)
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
}



bool SB16::sb16_init(sb16 *dev) {
    if (!sb16_reset_dsp()) {
        if (pci_enumerate(sb16_find_callback, dev) != PCI_STATUS_SUCCESS) 
            return false;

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


bool sb16_pci_init(sb16 *dev) {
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


SB16::SB16() {
    memcpy(vendor, "SB16", 5);
    found = sb16_init(&device);

    if (device.legacy) {
        if (!sb16_legacy_init()) {
            found = false;
            printf("SB16: legacy soundblaster init failed\n");
        }

    } else if (!device.legacy) {
        if (!sb16_pci_init(&device)) {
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

bool legacy = false;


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

extern "C" void SB_handler(void) {
    if (cycles == 0) {
        if (legacy)
            inb(io_base + ((current_mode == BIT8) ? DSP_READ_STATUS : DSP_IA));
        streaming = false;
        buffer_index = 0;
        return;
    }

    memcpy(dma, stream_buff+buffer_index, (remaining_length < buffer_size) ? (remaining_length % buffer_size) : buffer_size);
    bytes_copied = (remaining_length < buffer_size) ? (remaining_length % buffer_size) : buffer_size;
    buffer_index += (remaining_length < buffer_size) ? (remaining_length % buffer_size) : buffer_size;
    remaining_length -= (remaining_length < buffer_size) ? (remaining_length % buffer_size) : buffer_size;

    if (legacy) {
        legacy_sb16_stream();
        inb(io_base + ((current_mode == BIT8) ? DSP_READ_STATUS : DSP_IA));
    }
}


void SB16::stream(SampleRate hz, u8 mode, bool stereo, void *buffer, u64 length) {
    if (streaming || !found)
        return;

    dma = (void *)sb16_dma.virtual_address;

    if (mode == BIT8)
        buffer_size = 0xFFFF;
    else 
        buffer_size = 0xFFFC;

    stream_buff = buffer;
    memcpy(dma, buffer, (length < buffer_size) ? (length % buffer_size) : buffer_size);
    bytes_copied = (length < buffer_size) ? (length % buffer_size) : buffer_size;
    buffer_index += (length < buffer_size) ? (length % buffer_size) : buffer_size;
    streaming = true;
    legacy = device.legacy;
    remaining_length = length - ((length < buffer_size) ? (length % buffer_size) : buffer_size);

    rate = sample_rate_hz(hz);
    current_mode = mode;
    current_stereo = stereo;

    cycles = (length + (buffer_size-1)) / buffer_size;
    if (device.legacy) {
        legacy_sb16_stream();
    } 
}
