/* ac97.c - AC'97 controllers: Intel ICH family and compatibles (ICH0..ICH7, 440MX, ESB,
   nVidia nForce..MCP51, AMD 768/8111, SiS 7012), VIA 82C686 and VT8233/8235/8237.
   Variable-rate codecs play at their accepted rate. Fixed-rate codecs play at 48 kHz. */
#include "x86-64/ports.h"
#include "uint_definitions.h"
#include "drivers/sound/ac97_internal.h"
#include "drivers/sound/pcm.h"
#include "drivers/display/vga.h"
#include "drivers/pci/pci.h"
#include "x86-64/memory/memory.h"
#include "x86-64/memory/kmalloc.h"

#define MAXAC       2
#define NBDL        32
#define PERIOD      2048
#define RINGSIZE    (PERIOD * NBDL)

/* codec registers */
#define CR_RESET    0x00
#define AC_MASTER   0x02
#define AC_HP       0x04
#define AC_MONO     0x06
#define AC_MIC      0x0E
#define AC_LINE     0x10
#define AC_CD       0x12
#define AC_AUX      0x16
#define AC_PCM      0x18
#define AC_RECSEL   0x1A
#define AC_RECGAIN  0x1C
#define AC_POWER    0x26
#define AC_EXTID    0x28
#define AC_EXTCTL   0x2A
#define AC_DACRATE  0x2C
#define AC_ADCRATE  0x32
#define AC_VID1     0x7C
#define AC_VID2     0x7E

/* ICH bus master */
#define PI          0x00
#define PO          0x10
#define BDBAR       0x00
#define CIV         0x04
#define LVI         0x05
#define XSR         0x06
#define PICB        0x08
#define XCR         0x0B
#define GLOB_CNT    0x2C
#define GLOB_STA    0x30
#define CAS         0x34

#define K_ICH   0
#define K_SIS   1
#define K_NV    2
#define K_VIA   3       /* 82C686 */
#define K_VIA8  4       /* VT8233 and later */
#define K_EXT   5       /* the codec of another controller (ac97_ext: Ensoniq ES1371) */

struct ac97 {
    struct adev a;
    struct pcidev pci;
    int kind;
    u16 nam, nabm;
    u32 *bdl[2];
    u8 *ringbuf[2];
    u8 mbits;           /* master attenuation steps: 31 or 63 */
    u8 hbits;
    u8 vra;
    u16 coff;           /* ICH: codec register block (0 primary, 80h secondary codec) */
    void *xctx;         /* K_EXT: the controller and its codec access */
    u16 (*xrd)(void *ctx, int reg);
    void (*xwr)(void *ctx, int reg, u16 v);
};

static struct ac97 *ctrls[MAXAC];
static int nctrl;
static struct ac97 *selected;

struct demcb dcb = {0};
struct demcb *cb = &dcb;

/* ---------------------------------------------------------------- codec access */

static int via_wait(struct ac97 *c)
{
    u32 t0 = plat_ms();
    while (inl((u16)(c->nam + 0x80)) & 0x01000000UL)
        if (plat_ms() - t0 > 5) return -1;
    return 0;
}

static void ich_cas(struct ac97 *c)
{
    u32 t0 = plat_ms();
    if (c->kind == K_SIS || c->kind == K_NV) return;
    while (inb((u16)(c->nabm + CAS)) & 1)
        if (plat_ms() - t0 > 2) break;
}

static u16 crd(struct ac97 *c, int reg)
{
    if (c->kind == K_EXT) return c->xrd(c->xctx, reg);
    if (c->kind >= K_VIA) {
        u32 v, t0;
        via_wait(c);
        outl((u16)(c->nam + 0x80), ((u32)reg << 16) | 0x00800000UL);
        udelay(20);
        via_wait(c);
        t0 = plat_ms();
        while (!((v = inl((u16)(c->nam + 0x80))) & 0x02000000UL))
            if (plat_ms() - t0 > 5) return 0xFFFF;
        udelay(25);
        return (u16)inl((u16)(c->nam + 0x80));
    }
    ich_cas(c);
    return inw((u16)(c->nam + c->coff + reg));
}

static void cwr(struct ac97 *c, int reg, u16 v)
{
    if (c->kind == K_EXT) {
        c->xwr(c->xctx, reg, v);
        return;
    }
    if (c->kind >= K_VIA) {
        via_wait(c);
        outl((u16)(c->nam + 0x80), ((u32)reg << 16) | v);
        via_wait(c);
        return;
    }
    ich_cas(c);
    outw((u16)(c->nam + c->coff + reg), v);
}

/* ---------------------------------------------------------------- ThinkPad
   IBM ThinkPads have a volume level and mute switch in the embedded controller (register 30h:
   level in bits 3:0, mute in bit 6) behind the codec, set with the volume buttons. A muted
   or zero level keeps the speaker and headphones silent whatever the codec plays: the driver
   unmutes it at the start, as IBM's own driver does. */
static int ec_wait(u8 mask, u8 want)
{
    u32 t0 = plat_ms();
    while ((inb(0x66) & mask) != want)
        if (plat_ms() - t0 > 5) return -1;
    return 0;
}

static int ec_read(u8 reg, u8 *v)
{
    if (ec_wait(2, 0)) return -1;
    outb(0x66, 0x80);
    if (ec_wait(2, 0)) return -1;
    outb(0x62, reg);
    if (ec_wait(1, 1)) return -1;
    *v = inb(0x62);
    return 0;
}

static int ec_write(u8 reg, u8 v)
{
    if (ec_wait(2, 0)) return -1;
    outb(0x66, 0x81);
    if (ec_wait(2, 0)) return -1;
    outb(0x62, reg);
    if (ec_wait(2, 0)) return -1;
    outb(0x62, v);
    return ec_wait(2, 0);
}

static void tp_unmute(void)
{
    u8 v = 0, n;
    u64 f;
    if (cb->opts2 & OPT2_NOTPVOL) return;
    if (inb(0x66) == 0xFF) return;                          /* no embedded controller */
    f = lock_irqs();
    if (ec_read(0x30, &v) == 0 && ((v & 0x40) || !(v & 0x0F))) {
        n = (u8)((v & ~0x40) | ((v & 0x0F) ? 0 : 0x07));
        if (ec_write(0x30, n) == 0) {
            unlock_irqs(f);
            printf("ac97: ThinkPad volume %u%s -> %u (volume buttons)\n", v & 0x0F, (v & 0x40) ? " muted" : "",
                    n & 0x0F);
            return;
        }
    }
    unlock_irqs(f);
}

/* ---------------------------------------------------------------- mixer */

/* attenuation register value (1.5 dB steps from the top) of a volume, linear in amplitude */
static u16 att(u32 v, int steps)
{
    u32 a = aeng_att_cdb(v);
    a = a == 0xFFFFFFFFUL ? (u32)steps : (a + 75) / 150;
    return (u16)(a > (u32)steps ? (u32)steps : a);
}

static u16 stereo_att(u32 lr, int steps)
{
    u32 l = lr & 0xFFFF, r = lr >> 16;
    if (!l && !r) return 0x8000;
    return (u16)((att(l, steps) << 8) | att(r, steps));
}

static void set_vol(struct adev *a, int ctl, u32 lr)
{
    struct ac97 *c = a->priv;
    switch (ctl) {
    case MX_MASTER:
        cwr(c, AC_MASTER, stereo_att(lr, c->mbits));
        cwr(c, AC_HP, stereo_att(lr, c->hbits));
        cwr(c, AC_MONO, (u16)(lr ? att(((lr & 0xFFFF) + (lr >> 16)) / 2, c->mbits) : 0x8000));
        break;
    case MX_INGAIN:
    {
        u32 l = (lr & 0xFFFF) * 15 / 65535, r = (lr >> 16) * 15 / 65535;
        cwr(c, AC_RECGAIN, (u16)((l << 8) | r));
        break;
    }
    case MX_CD:
        cwr(c, AC_CD, stereo_att(lr, 31));
        break;
    case MX_LINE:
        cwr(c, AC_LINE, stereo_att(lr, 31));
        break;
    }
}

static void set_src(struct adev *a, int src)
{
    struct ac97 *c = a->priv;
    u16 v = src == AS_MIC ? 0 : src == AS_CD ? 1 : src == AS_AUX ? 3 : src == AS_LINE ? 4 : 5;
    cwr(c, AC_RECSEL, (u16)((v << 8) | v));
    cwr(c, AC_MIC, src == AS_MIC ? 0x8048 : 0x8008);        /* +20 dB boost while recording from it */
}

static int steps_of(struct ac97 *c, int reg)
{
    u16 v;
    cwr(c, reg, 0x2020);
    v = crd(c, reg);
    return (v & 0x20) ? 63 : 31;
}

static int codec_init(struct ac97 *c)
{
    u32 t0;
    u16 ext, v1, v2;
    cwr(c, CR_RESET, 0);
    t0 = plat_ms();
    while ((crd(c, AC_POWER) & 0x0F) != 0x0F)
        if (plat_ms() - t0 > 1000) break;
    v1 = crd(c, AC_VID1);
    v2 = crd(c, AC_VID2);
    if ((v1 == 0xFFFF && v2 == 0xFFFF) || (!v1 && !v2)) return -1;
    cwr(c, AC_MASTER, 0x8808);
    if (!(crd(c, AC_MASTER) & 0x8000)) return -1;            /* a modem codec has no mixer */
    c->a.vid = v1;
    c->a.pid = v2;
    /* external amplifier on (EAPD = 0), everything powered */
    cwr(c, AC_POWER, (u16)((cb->opts & OPT_INVEAPD) ? 0x8000 : 0));
    t0 = plat_ms();
    while ((crd(c, AC_POWER) & 0x0F) != 0x0F && plat_ms() - t0 < 500) ;
    if (v1 == 0x4352 && (v2 & 0xFF00) == 0x5900)
        cwr(c, 0x5E, 0x0080);       /* Cirrus Logic CS4297A..CS4299, CS420x: AC mode (as Linux) */
    ext = crd(c, AC_EXTID);
    c->vra = (u8)(ext & 1);
    if (c->vra) {
        cwr(c, AC_EXTCTL, (u16)(crd(c, AC_EXTCTL) | 1));
        cwr(c, AC_DACRATE, 48000);
        cwr(c, AC_ADCRATE, 48000);
    }
    c->mbits = (u8)steps_of(c, AC_MASTER);
    c->hbits = (u8)steps_of(c, AC_HP);
    set_vol(&c->a, MX_MASTER, 0xFFFFFFFFUL);
    cwr(c, AC_PCM, 0x0808);                                 /* 0 dB */
    cwr(c, AC_AUX, 0x8808);
    cwr(c, AC_RECGAIN, 0x0808);
    set_vol(&c->a, MX_CD, 0xC000C000UL);
    set_vol(&c->a, MX_LINE, 0x8000);                        /* line-in pass-through off */
    cwr(c, AC_LINE, 0x8808);
    return 0;
}

/* ---------------------------------------------------------------- ICH bus master */

static int chan(int dir)
{
    return dir ? PI : PO;
}

static int ich_xsr(struct ac97 *c)
{
    return c->kind == K_SIS ? PICB : XSR;
}

static int ich_picb(struct ac97 *c)
{
    return c->kind == K_SIS ? XSR : PICB;
}

static void ich_reset_chan(struct ac97 *c, int base)
{
    u32 t0;
    outb((u16)(c->nabm + base + XCR), 0);
    t0 = plat_ms();
    while (!(inw((u16)(c->nabm + base + ich_xsr(c))) & 1) && plat_ms() - t0 < 10) ;
    outb((u16)(c->nabm + base + XCR), 2);
    t0 = plat_ms();
    while ((inb((u16)(c->nabm + base + XCR)) & 2) && plat_ms() - t0 < 10) ;
    outw((u16)(c->nabm + base + ich_xsr(c)), 0x1C);
}

static int ich_start(struct adev *a, int dir)
{
    struct ac97 *c = a->priv;
    struct ahw *h = dir ? &a->in : &a->out;
    int base = chan(dir), i;
    u32 *b = c->bdl[dir];
    u32 cnt = c->kind == K_SIS ? h->period : h->period / 2;
    ich_reset_chan(c, base);
    for (i = 0; i < NBDL; i++) {
        b[i * 2] = vphys(h->buf + (u32)i * h->period);
        b[i * 2 + 1] = cnt;
    }
    if (!h->noflush) flush_dma(b, NBDL * 8);
    outl((u16)(c->nabm + base + BDBAR), vphys(b));
    /* Keep one entry unpublished so a stalled ring cannot wrap unnoticed. */
    outb((u16)(c->nabm + base + LVI), NBDL - 2);
    outb((u16)(c->nabm + base + XCR), 1);
    return 0;
}

static void ich_stop(struct adev *a, int dir)
{
    ich_reset_chan(a->priv, chan(dir));
}

static u32 ich_pos(struct adev *a, int dir)
{
    struct ac97 *c = a->priv;
    struct ahw *h = dir ? &a->in : &a->out;
    int base = chan(dir), k;
    u32 civ = 0, picb = 0, bytes;
    for (k = 0; k < 10; k++) {
        civ = inb((u16)(c->nabm + base + CIV)) & 31;
        picb = inw((u16)(c->nabm + base + ich_picb(c)));
        if ((inb((u16)(c->nabm + base + CIV)) & 31) == civ) break;
    }
    bytes = c->kind == K_SIS ? picb : picb * 2;
    if (bytes > h->period) bytes = h->period;
    return civ * h->period + (h->period - bytes);
}

/* ---------------------------------------------------------------- VIA SGD */

static int via_chan(struct ac97 *c, int dir)
{
    if (c->kind == K_VIA) return dir ? 0x10 : 0x00;
    return dir ? 0x60 : 0x00;
}

static void via_halt(struct ac97 *c, int base)
{
    u32 t0 = plat_ms();
    outb((u16)(c->nam + base + 1), 0x40);                   /* terminate */
    while ((inb((u16)(c->nam + base)) & 0x80) && plat_ms() - t0 < 10) ;
    outb((u16)(c->nam + base + 1), 0);
    outb((u16)(c->nam + base), 0x03);
    if (c->kind == K_VIA) outb((u16)(c->nam + base + 2), 0);
}

static int via_start(struct adev *a, int dir)
{
    struct ac97 *c = a->priv;
    struct ahw *h = dir ? &a->in : &a->out;
    int base = via_chan(c, dir), i;
    u32 *b = c->bdl[dir];
    via_halt(c, base);
    for (i = 0; i < NBDL; i++) {
        b[i * 2] = vphys(h->buf + (u32)i * h->period);
        b[i * 2 + 1] = h->period | (i == NBDL - 1 ? 0x80000000UL : 0);
    }
    if (!h->noflush) flush_dma(b, NBDL * 8);
    outl((u16)(c->nam + base + 4), vphys(b));
    if (c->kind == K_VIA) {
        outb((u16)(c->nam + base + 2), 0xB0);               /* autostart, 16 bit, stereo */
        outb((u16)(c->nam + base + 1), 0x80);
    } else {
        if (!dir) {
            outb((u16)(c->nam + base + 2), 0);              /* SDX volume 0 dB */
            outb((u16)(c->nam + base + 3), 0);
        }
        outl((u16)(c->nam + base + 8), 0xFF000000UL | 0x00300000UL | (dir ? 0 : 0xFFFFFUL));
        outb((u16)(c->nam + base + 1), 0xA0);               /* start, autostart */
    }
    return 0;
}

static void via_stop(struct adev *a, int dir)
{
    struct ac97 *c = a->priv;
    via_halt(c, via_chan(c, dir));
}

static u32 via_pos(struct adev *a, int dir)
{
    struct ac97 *c = a->priv;
    struct ahw *h = dir ? &a->in : &a->out;
    int base = via_chan(c, dir);
    u32 ptr = inl((u16)(c->nam + base + 4)), cnt = inl((u16)(c->nam + base + 0x0C)), idx, left;
    if (c->kind == K_VIA8) {
        idx = cnt >> 24;
    } else {
        idx = (ptr - vphys(c->bdl[dir])) / 8;
        idx = (idx + NBDL - 1) % NBDL;                      /* the pointer is past the current entry */
    }
    left = cnt & 0xFFFFFFUL;
    if (left > h->period) left = h->period;
    return (idx % NBDL) * h->period + (h->period - left);
}

static void ac97_shutdown(struct adev *a)
{
    (void)a;
}

static struct adevops ich_ops = { ich_start, ich_stop, ich_pos, set_vol, set_src, NULL, ac97_shutdown };
static struct adevops via_ops = { via_start, via_stop, via_pos, set_vol, set_src, NULL, ac97_shutdown };

/* ---------------------------------------------------------------- probe */

static int kind_of(struct pcidev *p)
{
    static const u16 intel[] = { 0x2415, 0x2425, 0x2445, 0x2485, 0x24C5, 0x24D5, 0x25A6, 0x266E, 0x27DE,
                                 0x2698, 0x7195, 0 };
    static const u16 nv[] = { 0x01B1, 0x006A, 0x00DA, 0x00EA, 0x008A, 0x0059, 0x003A, 0x0068, 0x026B, 0 };
    int i;
    switch (p->vendor) {
    case 0x8086:
        for (i = 0; intel[i]; i++) if (intel[i] == p->device) return K_ICH;
        break;
    case 0x10DE:
        for (i = 0; nv[i]; i++) if (nv[i] == p->device) return K_NV;
        break;
    case 0x1022:
        if (p->device == 0x746D || p->device == 0x7445) return K_ICH;
        break;
    case 0x1039:
        if (p->device == 0x7012) return K_SIS;
        break;
    case 0x1106:
        if (p->device == 0x3058) return K_VIA;
        if (p->device == 0x3059) return K_VIA8;
        break;
    }
    /* another 04/01 function with the ICH register layout (two I/O BARs) */
    if (p->cls == 4 && p->sub == 1 && !(cb->opts & OPT_NOGENERIC) && pci_bar_io(p, 0) && pci_bar_io(p, 1))
        return K_ICH;
    return -1;
}

/* AC-link cold reset (as the Linux driver does: a codec the firmware powered down may look
   ready and still not answer), then the primary codec or, on boards that wire the audio
   codec as the secondary one, the secondary codec. The ThinkPad R32 takes a warm reset. */
static int ich_link(struct ac97 *c)
{
    pci_address_t address = {
        .segment = 0,
        .bus = c->pci.bus,
        .device = c->pci.dev,
        .function = c->pci.fn
    };

    u32 t0, cnt = inl((u16)(c->nabm + GLOB_CNT)), st;
    int warm = c->pci.vendor == 0x8086 && pci_read16(address, 0x2C) == 0x1014 &&
               pci_read16(address, 0x2E) == 0x051F;
    /* bus masters still running from before a warm restart (DOS, Windows) stop first */
    ich_reset_chan(c, PI);
    ich_reset_chan(c, PO);
    ich_reset_chan(c, 0x20);
    outl((u16)(c->nabm + GLOB_STA), inl((u16)(c->nabm + GLOB_STA)) & 0x00000F00UL);    /* status bits */
    cnt &= ~0x00300000UL & ~8UL;                        /* 2 channels, AC-link on */
    if (c->kind == K_SIS || c->kind == K_NV || warm) {
        if (!(cnt & 2)) outl((u16)(c->nabm + GLOB_CNT), cnt | 2);
        else outl((u16)(c->nabm + GLOB_CNT), cnt | 4);  /* warm reset */
    } else {
        outl((u16)(c->nabm + GLOB_CNT), cnt & ~6UL);     /* cold reset asserted */
        udelay(20);
        outl((u16)(c->nabm + GLOB_CNT), (cnt & ~4UL) | 2);
        sleep_ms(1);
    }
    t0 = plat_ms();
    while ((inl((u16)(c->nabm + GLOB_CNT)) & 4) && plat_ms() - t0 < 250) ;
    t0 = plat_ms();
    while (!(inl((u16)(c->nabm + GLOB_STA)) & 0x300) && plat_ms() - t0 < 1000) ;
    t0 = plat_ms();
    while ((inl((u16)(c->nabm + GLOB_STA)) & 0x300) != 0x300 && plat_ms() - t0 < 50) ;   /* the other one */
    if (c->kind == K_SIS) outw((u16)(c->nabm + 0x4C), (u16)(inw((u16)(c->nabm + 0x4C)) | 1));
    st = inl((u16)(c->nabm + GLOB_STA));
    c->coff = 0;
    if (!(st & 0x100) && (st & 0x200) && c->kind == K_ICH) c->coff = 0x80;
    if (!(st & 0x300) && c->kind == K_ICH) {
        /* some codecs (Cirrus Logic CS4299 of the ThinkPad T23) answer although the ready bit
           never comes: the vendor ID read decides */
        printf("ac97: no codec ready bit (GLOB_STA %ux), trying anyway\n", st);
        return 0;
    }
    return (st & 0x300) ? 0 : -1;
}

static int via_link(struct ac97 *c)
{
    struct pcidev *p = &c->pci;
    u32 t0;

    pci_address_t address = {
        .segment = 0,
        .bus = p->bus,
        .device = p->dev,
        .function = p->fn
    };

    if (!(pci_read8(address, 0x40) & 1)) {
        pci_write8(address, 0x41, 0xE0);
        udelay(100);
        pci_write8(address, 0x41, 0x60);
        udelay(2);
        pci_write8(address, 0x41, 0xCC);
        udelay(100);
    }
    if ((pci_read8(address, 0x41) & 0xCC) != 0xCC) {
        pci_write8(address, 0x41, 0xCC);
        udelay(100);
    }
    t0 = plat_ms();
    while (!(pci_read8(address, 0x40) & 1))
        if (plat_ms() - t0 > 750) return -1;
    return 0;
}

static void alloc_ring(struct ahw *h, u8 *buf)
{
    memset(h, 0, sizeof(*h));
    h->buf = buf;
    h->period = PERIOD;     
    h->size = h->period * NBDL;
    h->rate = 48000;
    h->present = 1;
    h->noflush = 1;         /* PCI bus masters of this generation snoop the CPU caches */
}

int ac97_probe(struct pcidev *p)
{
    struct ac97 *c;
    int kind = kind_of(p);
    static const char *const kn[] = { "Intel ICH compatible", "SiS 7012", "nVidia nForce", "VIA 82C686",
                                      "VIA VT8233" };
    int i;
    if (kind < 0) return -1;
    /* the DOS core probes again after Windows: same controller, same memory */
    for (i = 0; i < nctrl && PCI_BDF(&ctrls[i]->pci) != PCI_BDF(p); i++) ;
    if (i < nctrl) {
        c = ctrls[i];
        c->a.gone = 0;
    } else {
        if (nctrl >= MAXAC) return -1;
        c = kmalloc(sizeof(*c));
        if (!c) return -1;
        memset(c, 0, sizeof(*c));
    }
    c->pci = *p;
    c->kind = kind;
    
    pci_address_t address = {
        .segment = 0,
        .bus = p->bus,
        .device = p->dev,
        .function = p->fn
    };

    c->nam = (u16)pci_bar_io(p, 0);
    c->nabm = (u16)pci_bar_io(p, 1);
    if (!c->nam || (kind < K_VIA && !c->nabm)) goto fail;
    if (p->vendor == 0x8086 && p->device >= 0x24C5 && p->device != 0x7195)
        pci_write8(address, 0x41, (u8)(pci_read8(address, 0x41) | 1));  /* ICH4+: IOSE */
    pci_enable(&address, 0, 1, 1);
    if (kind >= K_VIA ? via_link(c) : ich_link(c)) {
        printf("ac97: %u:%u.%u %s: codec not ready\n",
               (unsigned int)p->bus, (unsigned int)p->dev, (unsigned int)p->fn, kn[kind]);
        goto fail;
    }

    c->a.priv = c;
    if (codec_init(c)) {
        if (c->coff || kind != K_ICH || !(inl((u16)(c->nabm + GLOB_STA)) & 0x200)) {
            printf("ac97: %u:%u.%u no codec\n",
                   (unsigned int)p->bus, (unsigned int)p->dev, (unsigned int)p->fn);
            goto fail;
        }
        c->coff = 0x80;             /* the primary is a modem codec or absent */
        if (codec_init(c)) {
            printf("ac97: %u:%u.%u no audio codec\n",
                   (unsigned int)p->bus, (unsigned int)p->dev, (unsigned int)p->fn);
            goto fail;
        }
    }
    if (c->coff)
        printf("ac97: %u:%u.%u audio codec is the secondary codec\n",
               (unsigned int)p->bus, (unsigned int)p->dev, (unsigned int)p->fn);
    if (pci_read16(address, 0x2C) == 0x1014) tp_unmute();
    if (i == nctrl) {
        for (int dir = 0; dir < 2; dir++) {
            c->ringbuf[dir] = dma_alloc(RINGSIZE);
            c->bdl[dir] = dma_alloc(NBDL * 8);
            if (!c->ringbuf[dir] || !c->bdl[dir] ||
                vphys(c->ringbuf[dir]) > UINT32_MAX - (RINGSIZE - 1) ||
                vphys(c->bdl[dir]) > UINT32_MAX - (NBDL * 8 - 1))
                goto fail;
        }
        ctrls[nctrl++] = c;
    }
    alloc_ring(&c->a.out, c->ringbuf[0]);
    alloc_ring(&c->a.in, c->ringbuf[1]);
    c->a.ops = kind >= K_VIA ? &via_ops : &ich_ops;
    c->a.priv = c;
    c->a.type = AT_AC97;
    c->a.caps = WINAC_OUT | WINAC_IN;
    c->a.insrcs = AS_MIC | AS_LINE | AS_CD | AS_AUX | AS_MIX;
    c->a.insrc = AS_MIC;
    c->a.hwvol = 1;
    set_src(&c->a, AS_MIC);
    printf("ac97: %u:%u.%u %s, codec %u%u, %s, master %d steps\n",
           (unsigned int)p->bus, (unsigned int)p->dev, (unsigned int)p->fn, kn[kind],
           c->a.vid, c->a.pid, c->vra ? "VRA" : "48 kHz", c->mbits);
    c->a.irq = c->pci.irq;
    c->a.pcivid = c->pci.vendor;
    c->a.pcidid = c->pci.device;
    c->a.loc = (u16)((c->pci.bus << 8) | (c->pci.dev << 3) | c->pci.fn);
    selected = c;
    return 0;

fail:
    if (i == nctrl) {
        for (int dir = 0; dir < 2; dir++) {
            if (c->ringbuf[dir]) dma_free(c->ringbuf[dir]);
            if (c->bdl[dir]) dma_free(c->bdl[dir]);
        }
        kfree(c);
    }
    return -1;
}


/* ---------------------------------------------------------------- the codec of another controller

   Controllers with their own DMA engine and an AC'97 codec (Ensoniq ES1371 / ES1373, Creative
   CT5880, Ectiva EV1938; es137x.c) use the codec part of this file through rd / wr. */
struct ac97 *ac97_ext(void *ctx, u16 (*rd)(void *ctx, int reg), void (*wr)(void *ctx, int reg, u16 v))
{
    struct ac97 *c = dma_alloc(sizeof(*c));
    if (!c) return NULL;
    memset(c, 0, sizeof(*c));
    c->kind = K_EXT;
    c->xctx = ctx;
    c->xrd = rd;
    c->xwr = wr;
    c->a.priv = c;
    if (codec_init(c)) {
        dma_free(c);
        return NULL;
    }
    set_src(&c->a, AS_MIC);
    return c;
}

void ac97_ext_vol(struct ac97 *c, int ctl, u32 lr)
{
    set_vol(&c->a, ctl, lr);
}

void ac97_ext_src(struct ac97 *c, int src)
{
    set_src(&c->a, src);
}

/* vendor id 1 << 16 | vendor id 2, variable rate audio */
u32 ac97_ext_id(struct ac97 *c, int *vra)
{
    if (vra) *vra = c->vra;
    return (u32)c->a.vid << 16 | c->a.pid;
}


static struct ac97_playback {
    struct ac97 *controller;
    struct pcm_source pcm;
    u64 played;
    u64 filled;
    u32 last_pos;
} playback;

static void fill_period(struct ac97_playback *stream)
{
    struct ahw *hw = &stream->controller->a.out;
    u8 *dst = hw->buf + stream->filled % hw->size;
    u64 remaining = stream->filled < stream->pcm.bytes ? stream->pcm.bytes - stream->filled : 0;
    u32 count = remaining < hw->period ? (u32)remaining : hw->period;
    if (count) pcm_read(&stream->pcm, dst, stream->filled, count);
    if (count < hw->period) memset(dst + count, 0, hw->period - count);
    if (!hw->noflush) flush_dma(dst, hw->period);
    stream->filled += hw->period;
}

bool ac97_playback_active(void)
{
    return playback.controller != NULL;
}

static void finish_playback(void)
{
    struct adev *a = &playback.controller->a;
    a->ops->stop(a, 0);
    i16 *samples = playback.pcm.samples;
    playback = (struct ac97_playback){0};
    kfree(samples);
}

void ac97_playback_stop(void)
{
    u64 flags = lock_irqs();
    if (ac97_playback_active()) finish_playback();
    unlock_irqs(flags);
}

bool ac97_playback_start(u32 hz, i16 *pcm, u64 pcm_bytes)
{
    u64 flags = lock_irqs();
    struct ac97 *c = selected;
    bool started = false;
    if (c && !ac97_playback_active() && hz >= 8000 && hz <= 48000) {
        u32 output_rate = 48000;
        if (c->vra) {
            cwr(c, AC_DACRATE, (u16)hz);
            u16 accepted = crd(c, AC_DACRATE);
            if (accepted >= 8000 && accepted <= 48000) output_rate = accepted;
            else cwr(c, AC_DACRATE, 48000);
        }
        struct ac97_playback stream = { .controller = c };
        if (pcm_source_init(&stream.pcm, pcm, pcm_bytes, hz, output_rate)) {
            while (stream.filled < c->a.out.size) fill_period(&stream);
            if (!c->a.ops->start(&c->a, 0)) {
                playback = stream;
                started = true;
            }
        }
    }
    unlock_irqs(flags);
    return started;
}

void ac97_poll(void)
{
    struct ac97 *c = playback.controller;
    if (!c) return;

    struct ahw *hw = &c->a.out;
    u32 pos = c->a.ops->pos(&c->a, 0) % hw->size;
    playback.played += (pos + hw->size - playback.last_pos) % hw->size;
    playback.last_pos = pos;

    u32 drain_bytes = playback.pcm.output_rate * 4 / 10; /* 100 ms of silence */
    if (playback.played >= playback.pcm.bytes && playback.played - playback.pcm.bytes >= drain_bytes) {
        finish_playback();
        return;
    }

    u64 complete = playback.played - playback.played % hw->period;
    if (playback.filled >= complete + hw->size) return;
    while (playback.filled < complete + hw->size) fill_period(&playback);
    if (c->kind < K_VIA) {
        u16 port = c->nabm + PO;
        outb(port + LVI, (complete / hw->period + NBDL - 2) % NBDL);
        if (inw(port + ich_xsr(c)) & 1) {
            outw(port + ich_xsr(c), 0x1C);
            outb(port + XCR, 1);
        }
    }
}

void ac97_set_vol(u32 amt)
{
    if (!selected) return;
    u32 level = (amt * 65535u + 50u) / 100u;
    set_vol(&selected->a, MX_MASTER, level | (level << 16));
}


static inline u32 ac97_steps_to_percent(u32 steps) {
    u32 percent = 100u << 16;

    for (u32 i = 0; i < steps; i++)
        percent = (u32)(((u64)percent * 55142u + 32768u) >> 16);

    return (percent + 32768u) >> 16;
}



u32 ac97_read_master(void) {
    struct ac97 *c = selected;
    if (!c)
        return 0;

    u16 raw = crd(c, AC_MASTER);
    if (raw & 0x8000u)
        return 0;

    u32 left = ac97_steps_to_percent((raw >> 8) & c->mbits);
    u32 right = ac97_steps_to_percent(raw & c->mbits);
    return (left + right + 1) / 2;
}
