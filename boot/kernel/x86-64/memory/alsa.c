#include "uint_definitions.h"
#include "drivers/sound/alsa.h"


void *snd_dma_dev_alloc(struct snd_dma_buffer *dmab, size_t size) {
    void *buffer = dma_alloc_coherent(dmab->dev.dev, size, &dmab->addr, 0);

    if (!buffer)
        return NULL;


    dmab->area = (unsigned char *)buffer;
    dmab->bytes = size;
    return buffer;
}


