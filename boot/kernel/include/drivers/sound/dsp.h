#ifndef DSP_H
#define DSP_H

#include "c_compat.h"
KERNEL_EXTERN_C_BEGIN

#include "uint_definitions.h"
#include "drivers/display/vga.h"
#include "x86-64/io.h"
#include "x86-64/memory/memory.h"
#include "drivers/pci/pci.h"
#include "x86-64/paging.h"

extern u64 lock_irqs(void);
extern void unlock_irqs(u64 flags);

struct pcidev {
    u8 bus, dev, fn, irq;
    u16 vendor, device;
    u8 cls, sub, prog, rev;
    u32 bar[6];
};


extern u32 plat_ms(void);
extern void udelay(u32 us);
extern void sleep_ms(u64 ms);

static inline u32 pci_bar_io(struct pcidev *p, int bar) {
    u32 v = p->bar[bar];
    if (!(v & 1)) return 0;
    return v & 0xFFFC;
}


static inline u32 aeng_att_cdb(u32 v) {
    u32 x, l2 = 0, bit;
    if (!v) return 0xFFFFFFFFUL;
    if (v >= 65535) return 0;
    x = (65535UL << 15) / v;                    /* Q15, >= 1.0 */
    while (x >= 65536UL) {
        x >>= 1;
        l2 += 65536UL;
    }
    for (bit = 32768UL; bit; bit >>= 1) {
        x = (x * x) >> 15;
        if (x >= 65536UL) {
            x >>= 1;
            l2 |= bit;
        }
    }
    return (u32)(((u64)l2 * 60206UL) >> 16) / 100;     /* 6.0206 dB per octave */
}


static inline void WR8(volatile void *address, u8 val) {
    io_outb((u64)address, val, MMIO);
}

static inline void WR16(volatile void *address, u16 val) {
    io_outw((u64)address, val, MMIO);
}

static inline void WR32(volatile void *address, u32 val) {
    io_outl((u64)address, val, MMIO);
}

static inline void WR64(volatile void *address, u64 val) {
    io_outq((u64)address, val, MMIO);
}

static inline u8 RD8(const volatile void *address) {
    return io_inb((u64)address, MMIO);
}

static inline u16 RD16(const volatile void *address) {
    return io_inw((u64)address, MMIO);
}

static inline u32 RD32(const volatile void *address) {
    return io_inl((u64)address, MMIO);
}

static inline u64 RD64(const volatile void *address) {
    return io_inq((u64)address, MMIO);
}


typedef i8 s8;
typedef i16 s16;
typedef i32 s32;
typedef i64 s64;

static inline u8 pci_rd8(u8 bus, u8 dev, u8 fn, u64 offset) {
    pci_address_t address = {
        .segment = 0,
        .bus = bus,
        .device = dev,
        .function = fn
    };

    return pci_read8(address, offset);
}


static inline u8 pci_rd16(u8 bus, u8 dev, u8 fn, u64 offset) {
    pci_address_t address = {
        .segment = 0,
        .bus = bus,
        .device = dev,
        .function = fn
    };

    return pci_read16(address, offset);
}


static inline u8 pci_rd32(u8 bus, u8 dev, u8 fn, u64 offset) {
    pci_address_t address = {
        .segment = 0,
        .bus = bus,
        .device = dev,
        .function = fn
    };

    return pci_read32(address, offset);
}



static inline void pci_wr8(u8 bus, u8 dev, u8 fn, u64 offset, u8 val) {
    pci_address_t address = {
        .segment = 0,
        .bus = bus,
        .device = dev,
        .function = fn
    };

    pci_write8(address, offset, val);
}


static inline void pci_wr16(u8 bus, u8 dev, u8 fn, u64 offset, u16 val) {
    pci_address_t address = {
        .segment = 0,
        .bus = bus,
        .device = dev,
        .function = fn
    };

    pci_write16(address, offset, val);
}


static inline void pci_wr32(u8 bus, u8 dev, u8 fn, u64 offset, u32 val) {
    pci_address_t address = {
        .segment = 0,
        .bus = bus,
        .device = dev,
        .function = fn
    };

    pci_write32(address, offset, val);
}


static inline void *plat_mmio(u64 phys, u64 size) {
    u64 offset = phys & 0xFFF;
    u64 pagebase = phys & ~0xFFF;

    size = size + offset;

    u64 pages = (size + 4095) >> 12;
    u64 virt = pagebase + BASE;
    create_mapping(virt, pagebase, pages, 0x13, KernelPML4);
    flush_pages(pagebase, pages);

    return (void *)(virt + offset);
}


static inline void pci_intx(struct pcidev *p, u16 val) {
    pci_address_t address = {0, p->bus, p->dev, p->fn};
    int status = pci_set_command_bits(address, PCI_COMMAND_INTX_DISABLE, val);
}

/* ---- platforms ---- */
#define DG_BYT  1                   /* Bay Trail, Cherry Trail, Broadwell: SST shim (dspsst.c) */
#define DG_SKL  2                   /* Skylake, Kaby Lake: cAVS 1.5, code loader DMA */
#define DG_APL  3                   /* Apollo Lake, Gemini Lake: cAVS 1.5+ */
#define DG_CNL  4                   /* Cannon / Coffee / Comet Lake: cAVS 1.8 */
#define DG_ICL  5                   /* Ice Lake, Jasper Lake: cAVS 2.0 */
#define DG_TGL  6                   /* Tiger / Alder / Raptor Lake, Elkhart Lake: cAVS 2.5 */
#define DG_MTL  7                   /* Meteor / Arrow Lake: ACE 1.x */
#define DG_LNL  8                   /* Lunar Lake: ACE 2.0 */
#define DG_PTL  9                   /* Panther / Wildcat Lake: ACE 3.0 */
#define DG_NVL  10                  /* Nova Lake: ACE 4.0 */

#define DPF_PROCEN  0x08            /* stream format written with PROCEN off (APL quirk) */

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define ALIGN_UP(x, a) (((x) + (a) - 1) & ~((a) - 1))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* Additional option bits in demcb.opts. */
#define OPT_HDAGPIO     (1u << 2)
#define OPT_HDAIMM      (1u << 3)
#define OPT_POSBUF      (1u << 4)

/* Additional option bits in demcb.opts2. */
#define OPT2_NODSP      (1u << 1)
#define OPT2_DSP        (1u << 2)

struct demcb {
    u16 opts;
    u16 opts2;
};

struct dspplat {
    const char *name;
    u8 gen, flags;
};

/* ---- the DSP of one controller ---- */
struct dsp {
    const struct dspplat *pl;
    struct pcidev pci;
    u8 *hda;                        /* HD Audio registers (BAR 0) */
    u8 *bar;                        /* DSP registers and memory windows (BAR 4) */
    u8 *pp, *spib, *ml, *drsm;      /* HD Audio extended capabilities */
    int nin, nout;                  /* streams: capture 0..nin-1, playback nin.. */
    u16 streams_used;               /* host streams in use (bit per descriptor) */
    u16 links_used;                 /* link streams in use */
    struct dsp *next;
};

/* dsp.c */
const struct dspplat *dsp_platform(u16 vendor, u16 device);
struct dsp *dsp_attach(struct pcidev *p, u8 *hda, int with_codecs);
void dsp_detach(struct dsp *d);
int dsp_stream_get(struct dsp *d, int dir);        /* host stream descriptor, -1 if none */
void dsp_stream_put(struct dsp *d, int idx);
int dsp_stream_prepare(struct dsp *d, int idx, u32 *bdl, u8 *buf, u32 size, u32 period, u16 fmt);
void dsp_stream_run(struct dsp *d, int idx, int run);
u32 dsp_stream_pos(struct dsp *d, int idx);
int dsp_link_get(struct dsp *d, int dir);          /* HD Audio link DMA, -1 if none */
int dsp_link_tag(struct dsp *d, int idx);
void dsp_link_put(struct dsp *d, int idx);
void dsp_link_prepare(struct dsp *d, int idx, int tag, u16 fmt);
void dsp_link_run(struct dsp *d, int idx, int run);
void dsp_link_ssp_out(struct dsp *d, int tag, int on);  /* ACE 2+: SSP link output stream id valid */
void dsp_shutdown_all(void);
extern struct dsp *dsp_list;

KERNEL_EXTERN_C_END

#endif
