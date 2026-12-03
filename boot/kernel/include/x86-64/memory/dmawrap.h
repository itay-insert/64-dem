#ifndef DMAWRAP_H
#define DMAWRAP_H

#include "c_compat.h"
KERNEL_EXTERN_C_BEGIN

#include "uint_definitions.h"
#include "x86-64/memory/dma.h"
#include <stddef.h>


struct snd_pcm_runtime {
    u8 *dma_area;
    u64 dma_addr;   
    u64 dma_bytes; 
};


struct device {
    u64 coherent_dma_mask;  
};


typedef u64 dma_addr_t;
typedef u32 gfp_t;


/* Reserve a channel. Keep device_id valid until its reservation is removed. */
int increase_wraps(u32 channel_number, char *device_id);
/* Remove the oldest reservation whose device ID matches by string contents. */
int decrease_warps(char *device_id);

extern void *dma_alloc_coherent(struct device *dev, size_t size, dma_addr_t *dma_handle, gfp_t flags);

#ifdef CONFIG_ISA_DMA_API
extern int request_dma(unsigned int dmanr, const char *device_id);
extern void free_dma(unsigned int dmanr);
#endif


KERNEL_EXTERN_C_END

#endif
