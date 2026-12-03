#ifndef DMA_H
#define DMA_H

#include "uint_definitions.h"
#include "c_compat.h"

KERNEL_EXTERN_C_BEGIN

typedef struct {
    int status;
    u64 SizeInPages;
    u64 virtual_address;
    u64 physical_address;
} dma_ret;

dma_ret allocate_dma(u64 size);
void free_dma(u64 base);

u64 dma_phys_to_virt(u64 phys);

void flush_dma(void *ptr, u64 size);
u64 vphys(void *buffer);
void *dma_alloc(u64 size);
void dma_free(void *alloc);

KERNEL_EXTERN_C_END

#endif
