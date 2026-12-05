#ifndef AC97_INTERNAL_H
#define AC97_INTERNAL_H


#include "c_compat.h"
#include <stdbool.h>
KERNEL_EXTERN_C_BEGIN

#include "uint_definitions.h"

/* Sound engine constants used by the imported AC'97 codec code. */
#define MX_MASTER       0
#define MX_INGAIN       1
#define MX_CD           2
#define MX_LINE         3
#define MX_MUTE         4
#define MX_COUNT        5

#define AS_MIC          0
#define AS_LINE         1
#define AS_CD           2
#define AS_AUX          3
#define AS_MIX          4

#define WINAC_OUT       (1u << 0)
#define WINAC_IN        (1u << 1)

/* Standalone-kernel defaults for the imported driver options. */
#define OPT_INVEAPD     (1u << 0)
#define OPT_NOGENERIC   (1u << 1)
#define OPT2_NOTPVOL    (1u << 0)
#define PM_DOS          1
#define PCI_BDF(p)      (((u32)(p)->bus << 8) | ((u32)(p)->dev << 3) | (p)->fn)

struct adev;

struct adevops {
    int (*start)(struct adev *a, int dir);          /* hardware ring of out (0) / in (1) running */
    void (*stop)(struct adev *a, int dir);
    u32 (*pos)(struct adev *a, int dir);            /* DMA position, bytes into the ring */
    void (*set_vol)(struct adev *a, int ctl, u32 lr);   /* MX_*: 0..65535 left | right << 16 */
    void (*set_src)(struct adev *a, int src);       /* AS_* input source */
    void (*poll)(struct adev *a);                   /* periodic work (jack sense, USB) */
    void (*shutdown)(struct adev *a);
    void (*midi)(struct adev *a, const u8 *msg, int len);   /* USB MIDI out */
};

struct ahw {                    /* one direction: hardware ring, 16-bit stereo */
    u8 *buf;
    u32 size;                   /* bytes, multiple of the period */
    u32 period;                 /* bytes per period */
    u32 rate;
    u32 fill;                   /* out: bytes written ahead (total); in: bytes taken (total) */
    u32 hwtotal;                /* bytes the device has played / captured (total) */
    u32 lastpos;
    u8 running;
    u8 present;
    u8 users;                   /* open streams */
    u8 noflush;                 /* DMA is cache coherent */
    u32 idle;                   /* plat_ms() when it became idle, 0 busy */
    u32 late;                   /* times the device played data we had not written yet */
    u32 zeroed;                 /* out: silence written up to here (total), ahead of fill */
    u32 latms;                  /* out: how far ahead to mix (ms), 0: the default of the platform */
    u32 adapt;                  /* out: ms added to the default after the device ran dry */
};

#define MAXADEV     8           /* sound devices of the engine */

struct adev {
    struct adevops *ops;
    void *priv;
    int index;                  /* device number seen by WINSOUND.DRV */
    u8 type;                    /* AT_* */
    u8 caps;                    /* WINAC_* */
    u8 insrcs;                  /* AS_* bits available */
    u8 insrc;
    u16 vid, pid;
    char name[48];
    struct ahw out, in;
    u32 vol[MX_COUNT];          /* MX_*: left | right << 16 */
    u8 hwvol;                   /* MX_MASTER is done by the hardware */
    u8 mute;                    /* MX_MUTE: master muted */
    u8 gone;                    /* removed (USB): streams stay, nothing is played */
    u8 midiout;                 /* USB MIDI */
    u8 irq;                     /* the controller's interrupt line (0xFF none) */
    u16 pcivid, pcidid;         /* the controller */
    u16 loc;                    /* PCI bus << 8 | device << 3 | function, 0xFFFF none */
    u8 hidden;                  /* internal (the sound bridge to WINUSB): not listed to Windows */
    u8 cad1;                    /* HD Audio: codec address + 1 (its devnode in Windows 95/98/ME), 0 other */
    u16 usbid;                  /* USB: the device id (its devnode in Windows 95/98/ME), 0 other */
};

#define AT_HDA  1
#define AT_AC97 2
#define AT_USB  3
#define AT_ENS  4               /* Ensoniq AudioPCI family */
#define AT_EMU  5               /* Creative EMU10K1 / EMU10K2 */

/* the functions behind a controller for the Plug and Play enumerator of Windows 95/98/ME:
   HD Audio codec function groups, the devices of an Intel audio DSP */
struct afunc {
    u8 kind;                    /* AF_* */
    u8 index;                   /* HD Audio codec address, DSP device number */
    u8 hasdev;                  /* a sound device of the engine plays / records through it */
    u8 rsv;
    u32 vendev;                 /* HD Audio: codec vendor << 16 | device */
    u32 subsys;                 /* HD Audio: subsystem id */
    u32 rev;                    /* HD Audio: revision id */
    char name[48];              /* chip or device name */
};
#define AF_HDA_AUDIO    1       /* HD Audio codec with analog outputs */
#define AF_HDA_HDMI     2       /* HD Audio codec with HDMI / DisplayPort outputs only */
#define AF_HDA_MODEM    3       /* HD Audio modem function group */
#define AF_HDA_OTHER    4       /* other HD Audio audio function group */
#define AF_DSP_DMIC     5       /* Intel DSP: digital microphones */
#define AF_DSP_I2S      6       /* Intel DSP: I2S codec / amplifiers */
#define AF_DSP_SDW      7       /* Intel DSP: SoundWire codec / amplifiers */
#define AF_DSP_HDA      8       /* Intel DSP: HD Audio codec through the DSP */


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


struct demcb {
    u16 opts;
    u16 opts2;
};


extern u64 lock_irqs(void);
extern void unlock_irqs(u64 flags);
extern int ac97_probe(struct pcidev *p);
extern struct ac97 *ac97_ext(void *ctx, u16 (*rd)(void *ctx, int reg), void (*wr)(void *ctx, int reg, u16 v));
extern void ac97_ext_vol(struct ac97 *c, int ctl, u32 lr);
extern void ac97_ext_src(struct ac97 *c, int src);
extern u32 ac97_ext_id(struct ac97 *c, int *vra);
extern bool ac97_playback_start(u32 hz, i16 *pcm, u64 pcm_bytes);
extern bool ac97_playback_active(void);
extern void ac97_playback_stop(void);
extern void ac97_set_vol(u32 amt);
extern u32 ac97_read_master(void);

KERNEL_EXTERN_C_END
#endif
