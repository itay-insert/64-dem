#ifndef ALSA_H
#define ALSA_H


#include "c_compat.h"
KERNEL_EXTERN_C_BEGIN

#include "uint_definitions.h"
#include "x86-64/memory/dmawrap.h"
#include "x86-64/memory/kmalloc.h"
#include <stddef.h>

struct snd_dma_device {
    struct device *dev;
    int type;
};


struct snd_card {
    struct device *dev;
    void *private_data;  /* Per-card SB16 state */
    char driver[16];
    char shortname[32];
    char longname[80];
};

struct snd_dma_buffer {
    struct snd_dma_device dev;
    unsigned char *area; /* CPU virtual address */
    dma_addr_t addr;      /* Physical address for ISA DMA */
    size_t bytes;         /* Allocated buffer size in bytes */
};

struct snd_pcm_str {
    struct snd_pcm_substream *substream;
};



struct snd_pcm {
    struct snd_card *card;
    int device;                    /* PCM device number */
    unsigned int info_flags;
    char name[80];
    struct snd_pcm_str streams[2]; /* 0 = playback, 1 = capture */
    void *private_data;            /* SB16's struct snd_sb * */
};


struct snd_pcm_substream;
typedef unsigned long snd_pcm_uframes_t;

struct snd_pcm_runtime {
    unsigned char *dma_area;      /* CPU virtual address */
    dma_addr_t dma_addr;          /* Physical address for ISA DMA */
    size_t dma_bytes;             /* Active buffer size in bytes */

    unsigned int rate;            /* Sample rate in Hz */
    unsigned int channels;
    int format;                   /* PCM sample format */
    unsigned int frame_bits;      /* Bits per frame across all channels */
    snd_pcm_uframes_t buffer_size; /* Frames in the buffer */
    snd_pcm_uframes_t period_size; /* Frames per period */
};

struct snd_pcm_ops {
    int (*open)(struct snd_pcm_substream *);
    int (*close)(struct snd_pcm_substream *);
    int (*prepare)(struct snd_pcm_substream *);
    int (*trigger)(struct snd_pcm_substream *, int command);
    snd_pcm_uframes_t (*pointer)(struct snd_pcm_substream *);
};

struct snd_pcm_substream {
    struct snd_pcm *pcm;
    int stream;          /* 0 = playback, 1 = capture */
    int number;          /* Substream index within this direction */
    void *private_data;  /* SB16 chip pointer copied from pcm */

    const struct snd_pcm_ops *ops;
    struct snd_pcm_runtime *runtime;
    struct snd_dma_buffer dma_buffer;
    size_t dma_max;      /* Maximum preallocation size */
    unsigned int managed_buffer_alloc : 1;

    struct snd_pcm_substream *next;
};


extern void *snd_dma_dev_alloc(struct snd_dma_buffer *dmab, size_t size);
extern int snd_pcm_set_managed_buffer_all(struct snd_pcm *pcm, int type,
                                   struct device *dev, size_t size,
                                   size_t max);


KERNEL_EXTERN_C_END
#endif