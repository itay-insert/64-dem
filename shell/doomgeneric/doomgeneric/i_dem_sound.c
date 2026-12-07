#include <stddef.h>
#include <stdio.h>

#define malloc dem_alloc
#define free dem_free
#define realloc dem_realloc
#include "sys.h"
#undef malloc
#undef free
#undef realloc

#include "i_sound.h"
#include "deh_str.h"
#include "m_misc.h"
#include "w_wad.h"
#include "z_zone.h"

static boolean use_sfx_prefix;
static int active_channel = -1;
static snddevice_t devices[] = { SNDDEVICE_SB };

static boolean DemInitSound(boolean prefix)
{
    use_sfx_prefix = prefix;
    active_channel = -1;
    return true;
}

static int DemGetSfxLumpNum(sfxinfo_t *sfx)
{
    char name[9];
    if (sfx->link)
        sfx = sfx->link;
    M_snprintf(name, sizeof(name), "%s%s", use_sfx_prefix ? "ds" : "", DEH_String(sfx->name));
    return W_CheckNumForName(name);
}

static int DemSampleRate(unsigned rate)
{
    static const unsigned rates[] = {8000, 11025, 16000, 22050, 32000, 44100, 48000};
    for (unsigned i = 0; i < sizeof(rates) / sizeof(rates[0]); ++i) {
        if (rates[i] == rate)
            return (int)i;
    }
    return -1;
}

static int DemStartSound(sfxinfo_t *sfx, int channel, int vol, int sep)
{
    (void)sep;
    if (sfx->lumpnum < 0 || vol <= 0 || !stop_poll())
        return -1;

    int lump = sfx->lumpnum;
    int size = W_LumpLength(lump);
    if (size < 8)
        return -1;

    const byte *data = W_CacheLumpNum(lump, PU_STATIC);
    unsigned rate = data[2] | (data[3] << 8);
    u32 count = (u32)data[4] | ((u32)data[5] << 8)
              | ((u32)data[6] << 16) | ((u32)data[7] << 24);
    int rate_id = DemSampleRate(rate);
    byte *pcm = NULL;
    if (data[0] == 3 && data[1] == 0 && rate_id >= 0 &&
        count > 48 && count <= (u32)(size - 8)) {
        // DMX leaves 16 padding samples on either side of the PCM payload.
        pcm = dem_alloc(count - 32);
        if (pcm) {
            for (u32 i = 0; i < count - 32; ++i)
                pcm[i] = 128 + ((int)data[24 + i] - 128) * vol / 127;
        }
    }
    W_ReleaseLumpNum(lump);

    if (!pcm)
        return -1;

    // The kernel takes ownership of this allocation, including on failure.
    stream((u8)rate_id, 0, false, pcm, count - 32);
    if (stop_poll())
        return -1;

    active_channel = channel;
    return channel;
}

static boolean DemSoundIsPlaying(int channel)
{
    return channel >= 0 && channel == active_channel && !stop_poll();
}

static void DemStopSound(int channel)
{
    if (channel >= 0 && channel == active_channel) {
        if (!stop_poll())
            stop_playback();
        active_channel = -1;
    }
}

static void DemShutdownSound(void)
{
    DemStopSound(active_channel);
}

static void DemUpdateSound(void)
{
    if (active_channel >= 0 && stop_poll())
        active_channel = -1;
}

static void DemUpdateSoundParams(int channel, int vol, int sep)
{
    // Volume is applied when the hardware stream takes the sample buffer.
    (void)channel;
    (void)vol;
    (void)sep;
}

sound_module_t DG_sound_module = {
    .sound_devices = devices,
    .num_sound_devices = sizeof(devices) / sizeof(devices[0]),
    .Init = DemInitSound,
    .Shutdown = DemShutdownSound,
    .GetSfxLumpNum = DemGetSfxLumpNum,
    .Update = DemUpdateSound,
    .UpdateSoundParams = DemUpdateSoundParams,
    .StartSound = DemStartSound,
    .StopSound = DemStopSound,
    .SoundIsPlaying = DemSoundIsPlaying,
};
