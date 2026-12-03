#include "x86-64/memory/dmawrap.h"
#include "x86-64/memory/kmalloc.h"
#include "x86-64/memory/memory_helpers.h"
#include "x86-64/spinlock.h"

#define ENOENT 2   /* Device has no reservation */
#define ENOMEM 12  /* Table allocation failed */
#define EBUSY  16  /* Channel is already reserved */
#define EINVAL 22  /* Invalid channel or device ID */

#define ISA_DMA_CHANNEL_COUNT 8
#define ISA_DMA_CASCADE_CHANNEL 4

typedef struct {
    char *device_id;
    u32 channel_number;
    u32 physical_address;
} device_wrap;

static device_wrap *wraps;
static u64 wrap_count;
static u64 wrap_capacity;
static spinlock_t wraps_lock;


int increase_wraps(u32 channel_number, char *device_id, u32 physical_address) {
    if (channel_number >= ISA_DMA_CHANNEL_COUNT || device_id == NULL)
        return -EINVAL;
    if (channel_number == ISA_DMA_CASCADE_CHANNEL)
        return -EBUSY;

    spin_lock(&wraps_lock);
    for (u64 i = 0; i < wrap_count; i++) {
        if (wraps[i].channel_number == channel_number) {
            spin_unlock(&wraps_lock);
            return -EBUSY;
        }
    }

    if (wrap_count == wrap_capacity) {
        u64 new_capacity = wrap_count + 1;
        device_wrap *new_wraps = wraps == NULL
            ? kmalloc(sizeof(*wraps))
            : krealloc(wraps, wrap_capacity * sizeof(*wraps),
                       new_capacity * sizeof(*wraps));
        if (new_wraps == NULL) {
            spin_unlock(&wraps_lock);
            return -ENOMEM;
        }
        wraps = new_wraps;
        wrap_capacity = new_capacity;
    }

    wraps[wrap_count++] = (device_wrap){device_id, channel_number, physical_address};
    spin_unlock(&wraps_lock);
    return 0;
}

int decrease_warps(char *device_id) {
    if (device_id == NULL)
        return -EINVAL;

    spin_lock(&wraps_lock);
    u64 index = 0;
    while (index < wrap_count && strcmp(wraps[index].device_id, device_id) != 0)
        index++;
    if (index == wrap_count) {
        spin_unlock(&wraps_lock);
        return -ENOENT;
    }

    wrap_count--;
    for (; index < wrap_count; index++)
        wraps[index] = wraps[index + 1];

    if (wrap_count == 0) {
        kfree(wraps);
        wraps = NULL;
        wrap_capacity = 0;
    } else {
        device_wrap *new_wraps = krealloc(wraps, wrap_capacity * sizeof(*wraps),
                                         wrap_count * sizeof(*wraps));
        if (new_wraps != NULL) {
            wraps = new_wraps;
            wrap_capacity = wrap_count;
        }
    }

    spin_unlock(&wraps_lock);
    return 0;
}


void *dma_alloc_coherent(struct device *dev, size_t size, dma_addr_t *dma_handle, gfp_t flags) {
    if (size == 0)
        return NULL;

        
    dma_ret alloc = allocate_dma(size);
    if (alloc.physical_address & ~dev->coherent_dma_mask)
        return NULL;

    *dma_handle = alloc.physical_address;
    return (void *)alloc.virtual_address;
}


int request_dma(unsigned int dmanr, const char *device_id) {

}
