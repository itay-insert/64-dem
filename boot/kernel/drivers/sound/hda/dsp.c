/* Intel DSP register access and HD Audio host/link DMA helpers. */
#include "drivers/sound/dsp.h"

/* ---- HD Audio stream descriptor (HDA BAR) ---- */
#define SD(n)           (0x80 + (n) * 0x20)
#define SD_CTL          0x00
#define SD_STS          0x03
#define SD_LPIB         0x04
#define SD_CBL          0x08
#define SD_LVI          0x0C
#define SD_FMT          0x12
#define SD_BDLPL        0x18
#define SD_BDLPU        0x1C
#define SD_DPIB(n)      (0x1084 + (n) * 0x20)   /* DMA position in buffer of the host DMA */
#define SDC_SRST        0x01
#define SDC_RUN         0x02
#define SDC_INTS        0x1C            /* IOCE FEIE DEIE */
#define GCAP            0x00
#define HDA_LLCH        0x14

struct dsp *dsp_list;

/* ---------------------------------------------------------------- platforms */

static const struct dspplat pl_skl = { "skl", DG_SKL, 0 };
static const struct dspplat pl_apl = { "apl", DG_APL, DPF_PROCEN };
static const struct dspplat pl_glk = { "glk", DG_APL, DPF_PROCEN };
static const struct dspplat pl_cnl = { "cnl", DG_CNL, 0 };
static const struct dspplat pl_cfl = { "cfl", DG_CNL, 0 };
static const struct dspplat pl_cml = { "cml", DG_CNL, 0 };
static const struct dspplat pl_icl = { "icl", DG_ICL, 0 };
static const struct dspplat pl_jsl = { "jsl", DG_ICL, 0 };
static const struct dspplat pl_ehl = { "ehl", DG_TGL, 0 };
static const struct dspplat pl_tgl = { "tgl", DG_TGL, 0 };
static const struct dspplat pl_tglh = { "tglh", DG_TGL, 0 };
static const struct dspplat pl_adl = { "adl", DG_TGL, 0 };
static const struct dspplat pl_adls = { "adls", DG_TGL, 0 };
static const struct dspplat pl_adln = { "adln", DG_TGL, 0 };
static const struct dspplat pl_rpl = { "rpl", DG_TGL, 0 };
static const struct dspplat pl_rpls = { "rpls", DG_TGL, 0 };
static const struct dspplat pl_mtl = { "mtl", DG_MTL, 0 };
static const struct dspplat pl_arls = { "arls", DG_MTL, 0 };
static const struct dspplat pl_lnl = { "lnl", DG_LNL, 0 };
static const struct dspplat pl_ptl = { "ptl", DG_PTL, 0 };
static const struct dspplat pl_wcl = { "wcl", DG_PTL, 0 };
static const struct dspplat pl_nvl = { "nvl", DG_NVL, 0 };
static const struct dspplat pl_nvls = { "nvls", DG_NVL, 0 };

static const struct { u16 id; const struct dspplat *pl; } plats[] = {
    { 0x9D70, &pl_skl }, { 0xA170, &pl_skl }, { 0x9D71, &pl_skl }, { 0xA171, &pl_skl }, { 0xA2F0, &pl_skl },
    { 0x5A98, &pl_apl }, { 0x1A98, &pl_apl }, { 0x3198, &pl_glk },
    { 0x9DC8, &pl_cnl }, { 0xA348, &pl_cfl }, { 0x02C8, &pl_cml }, { 0x06C8, &pl_cml }, { 0xA3F0, &pl_cml },
    { 0xF1C8, &pl_cml },                            /* Rocket Lake-S (CNL-style PCH) */
    { 0x34C8, &pl_icl }, { 0x3DC8, &pl_icl }, { 0x38C8, &pl_jsl }, { 0x4DC8, &pl_jsl },
    { 0x4B55, &pl_ehl }, { 0x4B58, &pl_ehl },
    { 0xA0C8, &pl_tgl }, { 0x43C8, &pl_tglh }, { 0xF0C8, &pl_tgl },    /* Comet Lake-R uses TGL */
    { 0x51C8, &pl_adl }, { 0x51C9, &pl_adl }, { 0x51CC, &pl_adl }, { 0x51CD, &pl_adl },
    { 0x51CA, &pl_rpl }, { 0x51CB, &pl_rpl }, { 0x51CE, &pl_rpl }, { 0x51CF, &pl_rpl },
    { 0x7AD0, &pl_adls }, { 0x7A50, &pl_rpls }, { 0x54C8, &pl_adln },
    { 0x7E28, &pl_mtl }, { 0x7728, &pl_mtl }, { 0x7F50, &pl_arls },
    { 0xA828, &pl_lnl }, { 0xE428, &pl_ptl }, { 0xE328, &pl_ptl }, { 0x4D28, &pl_wcl },
    { 0xD328, &pl_nvl }, { 0x6E50, &pl_nvls },
    { 0, NULL }
};

const struct dspplat *dsp_platform(u16 vendor, u16 device)
{
    int i;
    if (vendor != 0x8086) return NULL;
    for (i = 0; plats[i].id; i++)
        if (plats[i].id == device) return plats[i].pl;
    return NULL;
}

/* ---------------------------------------------------------------- HD Audio capabilities */

static void find_caps(struct dsp *d)
{
    u32 off = RD32(d->hda + HDA_LLCH) & 0xFFFF;
    int guard = 16;
    while (off && off < 0x4000 && guard--) {
        u32 h = RD32(d->hda + off);
        switch ((h >> 16) & 0xFFF) {
        case 2: d->ml = d->hda + off; break;
        case 3: d->pp = d->hda + off; break;
        case 4: d->spib = d->hda + off; break;
        case 5: d->drsm = d->hda + off; break;
        }
        off = h & 0xFFFF;
    }
}

/* ACE 2+ multi-link: the extended (alternate) link of an IP (SSP 0xC0, DMIC 0xC1, UAOL 0xC2) */
#define ML_LCAP         0x00
#define ML_LOSIDV       0x08
#define ML_LEPTR        0x20
#define ML_LCAP_ALT     (1UL << 28)
#define ML_ID_SSP       0xC0

static u8 *ml_link(struct dsp *d, u32 id)
{
    u32 n, i;
    if (!d->ml || d->pl->gen < DG_LNL) return NULL;
    n = (RD32(d->ml + 4) & 0xF) + 1;
    for (i = 0; i < n; i++) {
        u8 *m = d->ml + 0x40 + 0x40 * i;
        u32 lcap = RD32(m + ML_LCAP);
        if (lcap != 0xFFFFFFFFUL && (lcap & ML_LCAP_ALT) && (RD32(m + ML_LEPTR) >> 24) == id) return m;
    }
    return NULL;
}

/* ACE 2+: output stream id valid on the SSP link for a playback link DMA stream tag
   (snd_hdac_ext_bus_link_set_stream_id / clear_stream_id) */
void dsp_link_ssp_out(struct dsp *d, int tag, int on)
{
    u8 *m = ml_link(d, ML_ID_SSP);
    u16 v;
    if (!m || tag <= 0 || tag > 15) return;
    v = RD16(m + ML_LOSIDV);
    if (on) v |= (u16)(1U << tag);
    else v &= (u16)~(1U << tag);
    WR16(m + ML_LOSIDV, v);
}

/* processing pipe registers of stream 'idx': host (PPHC) and link (PPLC) */
#define PPCTL           0x04
#define PPCTL_GPROCEN   (1UL << 30)
#define PPLC(d, i)      ((d)->pp + 0x10 + 0x10 * ((d)->nin + (d)->nout) + 0x10 * (i))
#define PPLCCTL         0x00
#define PPLCFMT         0x04
#define SPIB_CTL        0x04
#define SPIB_POS(i)     (0x08 + 0x08 * (i))

/* ---------------------------------------------------------------- host DMA streams */

/* a free host stream descriptor, the first one or (top) the last one */
static int stream_alloc(struct dsp *d, int dir, int top)
{
    int i, lo = dir ? 0 : d->nin, hi = dir ? d->nin : d->nin + d->nout;
    for (i = lo; i < hi; i++) {
        int k = top ? hi - 1 - (i - lo) : i;
        if (!(d->streams_used & (1U << k))) {
            d->streams_used |= (u16)(1U << k);
            return k;
        }
    }
    return -1;
}

/* streams of the sound devices from the last descriptor down: hda.c plays and records
   through the first output and input descriptors (coupled) */
int dsp_stream_get(struct dsp *d, int dir)
{
    return stream_alloc(d, dir, 1);
}

/* host and link DMA of a descriptor both free: coupled again (plain HD Audio stream) */
static void recouple(struct dsp *d, int idx)
{
    if (d->pp && !((d->streams_used | d->links_used) & (1U << idx)))
        WR32(d->pp + PPCTL, RD32(d->pp + PPCTL) & ~(1UL << idx));
}

void dsp_stream_put(struct dsp *d, int idx)
{
    if (idx < 0) return;
    d->streams_used &= (u16)~(1U << idx);
    recouple(d, idx);
}

static int stream_tag(struct dsp *d, int idx)
{
    return idx < d->nin ? idx + 1 : idx - d->nin + 1;
}

static int sd_wait_run(struct dsp *d, int idx, int run)
{
    u32 t0 = plat_ms();
    while (((RD8(d->hda + SD(idx) + SD_CTL) & SDC_RUN) != 0) != (run != 0))
        if (plat_ms() - t0 > 20) return -1;
    return 0;
}

static int sd_reset(struct dsp *d, int idx)
{
    u8 *s = d->hda + SD(idx);
    u32 t0;
    WR8(s + SD_CTL, RD8(s + SD_CTL) | SDC_SRST);
    t0 = plat_ms();
    while (!(RD8(s + SD_CTL) & SDC_SRST)) if (plat_ms() - t0 > 20) return -1;
    WR8(s + SD_CTL, RD8(s + SD_CTL) & ~SDC_SRST);
    t0 = plat_ms();
    while (RD8(s + SD_CTL) & SDC_SRST) if (plat_ms() - t0 > 20) return -1;
    return 0;
}

/* Configure a host DMA stream and its buffer descriptor list. */
static int stream_setup(struct dsp *d, int idx, u32 *bdl, int nbdl, u32 size, u16 fmt)
{
    u8 *s = d->hda + SD(idx);
    u32 mask = 1UL << idx;
    WR32(d->pp + PPCTL, RD32(d->pp + PPCTL) | mask);           /* decouple host and link DMA */
    WR8(s + SD_CTL, RD8(s + SD_CTL) & ~(SDC_RUN | SDC_INTS));
    sd_wait_run(d, idx, 0);
    WR8(s + SD_STS, 0x1C);
    if (sd_reset(d, idx)) return -1;
    WR32(s + SD_BDLPL, 0);
    WR32(s + SD_BDLPU, 0);
    WR32(s + 0, (RD32(s + 0) & ~0x00F00000UL) | ((u32)stream_tag(d, idx) << 20));
    WR32(s + SD_CBL, size);
    if (d->pl->flags & DPF_PROCEN) WR32(d->pp + PPCTL, RD32(d->pp + PPCTL) & ~mask);
    WR16(s + SD_FMT, fmt);
    if (d->pl->flags & DPF_PROCEN) WR32(d->pp + PPCTL, RD32(d->pp + PPCTL) | mask);
    WR16(s + SD_LVI, (u16)(nbdl - 1));
    WR32(s + SD_BDLPL, vphys(bdl));
    WR32(s + SD_BDLPU, 0);
    if (d->spib) {
        WR32(d->spib + SPIB_POS(idx), 0);
        WR32(d->spib + SPIB_CTL, RD32(d->spib + SPIB_CTL) & ~mask);
    }
    return 0;
}

int dsp_stream_prepare(struct dsp *d, int idx, u32 *bdl, u8 *buf, u32 size, u32 period, u16 fmt)
{
    u32 n = size / period, i;
    for (i = 0; i < n; i++) {
        bdl[i * 4] = vphys(buf + i * period);
        bdl[i * 4 + 1] = 0;
        bdl[i * 4 + 2] = period;
        bdl[i * 4 + 3] = 0;
    }
    if (!n) return -1;
    return stream_setup(d, idx, bdl, (int)n, size, fmt);
}

void dsp_stream_run(struct dsp *d, int idx, int run)
{
    u8 *s = d->hda + SD(idx);
    if (run) {
        WR8(s + SD_STS, 0x1C);
        WR8(s + SD_CTL, RD8(s + SD_CTL) | SDC_RUN);
    } else {
        WR8(s + SD_CTL, RD8(s + SD_CTL) & ~SDC_RUN);
        sd_wait_run(d, idx, 0);
        WR8(s + SD_STS, 0x1C);
    }
}

/* decoupled host DMA: the DMA position in buffer register (LPIB follows the link side) */
u32 dsp_stream_pos(struct dsp *d, int idx)
{
    return RD32(d->hda + SD_DPIB(idx));
}

/* ---------------------------------------------------------------- HD Audio link DMA */

int dsp_link_get(struct dsp *d, int dir)
{
    int i, lo = dir ? 0 : d->nin, hi = dir ? d->nin : d->nin + d->nout;
    for (i = hi - 1; i >= lo; i--)
        if (!(d->links_used & (1U << i))) {
            d->links_used |= (u16)(1U << i);
            return i;
        }
    return -1;
}

void dsp_link_put(struct dsp *d, int idx)
{
    if (idx < 0) return;
    d->links_used &= (u16)~(1U << idx);
    recouple(d, idx);
}

int dsp_link_tag(struct dsp *d, int idx)
{
    return stream_tag(d, idx);
}

void dsp_link_prepare(struct dsp *d, int idx, int tag, u16 fmt)
{
    u8 *l = PPLC(d, idx);
    u32 t0;
    WR32(d->pp + PPCTL, RD32(d->pp + PPCTL) | (1UL << idx));   /* decoupled */
    WR32(l + PPLCCTL, RD32(l + PPLCCTL) | 1);                  /* link stream reset */
    t0 = plat_ms();
    while (!(RD32(l + PPLCCTL) & 1) && plat_ms() - t0 < 20) ;
    WR32(l + PPLCCTL, RD32(l + PPLCCTL) & ~1UL);
    t0 = plat_ms();
    while ((RD32(l + PPLCCTL) & 1) && plat_ms() - t0 < 20) ;
    WR32(l + PPLCCTL, (RD32(l + PPLCCTL) & ~0x00F00000UL) | ((u32)tag << 20));
    WR16(l + PPLCFMT, fmt);
}

void dsp_link_run(struct dsp *d, int idx, int run)
{
    u8 *l = PPLC(d, idx);
    u32 t0 = plat_ms();
    if (run) WR32(l + PPLCCTL, RD32(l + PPLCCTL) | 2);
    else WR32(l + PPLCCTL, RD32(l + PPLCCTL) & ~2UL);
    while (((RD32(l + PPLCCTL) & 2) != 0) != (run != 0) && plat_ms() - t0 < 20) ;
}

static u32 bar_len(int gen)
{
    return gen == DG_SKL ? 0x10000UL : gen < DG_MTL ? 0x100000UL : 0x200000UL;
}

/* ---------------------------------------------------------------- attach */

/* Map controller registers for callers of the low-level DMA helpers. */
struct dsp *dsp_attach(struct pcidev *p, u8 *hda, int with_codecs)
{
    const struct dspplat *pl = dsp_platform(p->vendor, p->device);
    pci_address_t address = {0, p->bus, p->dev, p->fn};
    pci_bar_t bar;
    (void)with_codecs;

    if (!pl || pl->gen == DG_BYT || !hda)
        return NULL;
    if (pci_read_bar(address, 4, 0, &bar) != PCI_STATUS_SUCCESS ||
        bar.type != PCI_BAR_MEMORY || !bar.address)
        return NULL;

    struct dsp *d = dma_alloc(sizeof(*d));
    if (!d)
        return NULL;
    memset(d, 0, sizeof(*d));
    d->pl = pl;
    d->pci = *p;
    d->hda = hda;
    d->bar = plat_mmio(bar.address, bar_len(pl->gen));
    if (!d->bar)
        goto fail;

    u16 gcap = RD16(hda + GCAP);
    d->nin = (gcap >> 8) & 0xF;
    d->nout = (gcap >> 12) & 0xF;
    find_caps(d);
    if (!d->pp)
        goto fail;

    WR32(d->pp + PPCTL, RD32(d->pp + PPCTL) | PPCTL_GPROCEN);
    d->next = dsp_list;
    dsp_list = d;
    return d;

fail:
    dma_free(d);
    return NULL;
}

void dsp_detach(struct dsp *d)
{
    struct dsp **pp = &dsp_list;
    while (*pp && *pp != d)
        pp = &(*pp)->next;
    if (!*pp)
        return;
    *pp = d->next;

    for (int i = 0; i < d->nin + d->nout; i++) {
        u32 mask = 1U << i;
        if (d->streams_used & mask) {
            dsp_stream_run(d, i, 0);
            dsp_stream_put(d, i);
        }
        if (d->links_used & mask) {
            dsp_link_run(d, i, 0);
            dsp_link_put(d, i);
        }
    }
    WR32(d->pp + PPCTL, RD32(d->pp + PPCTL) & ~PPCTL_GPROCEN);
    dma_free(d);
}

void dsp_shutdown_all(void)
{
    while (dsp_list) dsp_detach(dsp_list);
}
