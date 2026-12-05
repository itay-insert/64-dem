#pragma once

#include <stdbool.h>
#include "uint_definitions.h"
#include "x86-64/memory/memory_helpers.h"

/* Interleaved signed 16-bit stereo PCM. Offsets and lengths are in bytes. */
struct pcm_source {
    i16 *samples;
    u64 frames;
    u64 bytes;
    u32 source_rate;
    u32 output_rate;
};

static inline bool pcm_source_init(struct pcm_source *pcm, i16 *samples, u64 bytes,
                                   u32 source_rate, u32 output_rate)
{
    u64 frames = bytes / 4;
    if (!samples || !frames || bytes % 4 || !source_rate || !output_rate)
        return false;

    /* Bound both the rounded length calculation and the phase used by pcm_read. */
    u32 max_rate = source_rate > output_rate ? source_rate : output_rate;
    if (frames > (UINT64_MAX - max_rate) / max_rate)
        return false;
    u64 output_frames = (frames * output_rate + source_rate - 1) / source_rate;
    if (output_frames > UINT64_MAX / 4)
        return false;

    pcm->samples = samples;
    pcm->frames = frames;
    pcm->bytes = output_frames * 4;
    pcm->source_rate = source_rate;
    pcm->output_rate = output_rate;
    return true;
}

static inline void pcm_read(const struct pcm_source *pcm, void *buffer, u64 offset, u32 bytes)
{
    if (pcm->source_rate == pcm->output_rate) {
        memcpy(buffer, (const u8 *)pcm->samples + offset, bytes);
        return;
    }

    i16 *dst = (i16 *)buffer;
    u64 phase = (offset / 4) * pcm->source_rate;
    i64 rate = pcm->output_rate;
    for (u32 i = 0; i < bytes / 4; i++, phase += pcm->source_rate) {
        u64 first = phase / (u64)rate;
        u64 next = first + (first + 1 < pcm->frames);
        i64 weight = phase % (u64)rate;
        const i16 *a = pcm->samples + 2 * first;
        const i16 *b = pcm->samples + 2 * next;
        dst[2 * i] = (i16)((a[0] * (rate - weight) + b[0] * weight) / rate);
        dst[2 * i + 1] = (i16)((a[1] * (rate - weight) + b[1] * weight) / rate);
    }
}
